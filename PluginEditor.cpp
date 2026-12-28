#include "PluginEditor.h"
#include "UI.h"

using namespace juce;

//==============================================================================
//  Panel principal: tamaño lógico fijo (1000 x 640) que se escala al redimensionar la ventana
//==============================================================================
class MainPanel : public Component, private Timer
{
public:
    static constexpr int W = 1000, H = 640;

    explicit MainPanel (BalanceProcessor& p)
        : proc (p), display (p), crestBar (p)
    {
        setLookAndFeel (&laf);
        texture = gfx::makeBrushedTexture();

        for (auto* c : std::initializer_list<Component*> { &display, &crestBar, &targetBox, &broadBtn, &fineBtn, &holdBtn, &resetBtn,
                                                           &filesBtn, &folderBtn, &openBtn })
            addAndMakeVisible (*c);

        broadBtn.setButtonText ("BROAD");  fineBtn.setButtonText ("FINE");
        resetBtn.setButtonText ("RESET");  holdBtn.setButtonText ("HOLD");
        filesBtn.setButtonText ("FROM FILES...");  folderBtn.setButtonText ("FROM FOLDER...");  openBtn.setButtonText ("OPEN TARGETS FOLDER");
        broadBtn.onClick = [this] { setView (0); };
        fineBtn.onClick  = [this] { setView (1); };
        resetBtn.onClick = [this] { proc.resetRequest.store (true); };
        holdAtt = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (p.apvts, ids::hold, holdBtn);
        filesBtn.onClick  = [this] { chooseFiles(); };
        folderBtn.onClick = [this] { chooseFolder(); };
        openBtn.onClick   = [] { bal::libraryDir().startAsProcess(); };

        tolK = std::make_unique<Knob> (p.apvts, ids::tol, "Tolerance");
        avgK = std::make_unique<Knob> (p.apvts, ids::avg, "Averaging");
        addAndMakeVisible (*tolK);  addAndMakeVisible (*avgK);

        targetBox.onChange = [this] { onTargetSelected(); };
        refreshTargetBox();
        updateViewButtons();

        setSize (W, H);
        startTimerHz (30);
    }

    ~MainPanel() override { stopTimer(); setLookAndFeel (nullptr); }

    //--------------------------------------------------------------------------
    void resized() override
    {
        displayPanel = { 14.f, 70.f, 972.f, 330.f };
        targetPanel  = { 14.f, 410.f, 640.f, 222.f };
        crestPanel   = { 664.f, 410.f, 322.f, 222.f };

        broadBtn.setBounds (30, 80, 90, 28);   fineBtn.setBounds (124, 80, 90, 28);
        holdBtn.setBounds (760, 78, 104, 32);  resetBtn.setBounds (872, 80, 96, 28);
        display.setBounds (28, 116, 944, 274);

        targetBox.setBounds (28, 448, 304, 30);
        filesBtn.setBounds (340, 448, 146, 30);
        folderBtn.setBounds (492, 448, 146, 30);
        openBtn.setBounds (28, 590, 210, 28);
        tolK->setBounds (430, 522, 100, 102);
        avgK->setBounds (536, 522, 100, 102);

        crestBar.setBounds (678, 446, 294, 70);
    }

    //--------------------------------------------------------------------------
    void paint (Graphics& g) override
    {
        g.setGradientFill (ColourGradient (Colour (0xff131316), 0, 0, col::bg, 0, (float) H, false));
        g.fillAll();
        g.setTiledImageFill (texture, 0, 0, 0.05f);
        g.fillAll();
        paintHeader (g);
        for (auto* r : { &displayPanel, &targetPanel, &crestPanel })
            gfx::drawMetalPanel (g, *r, texture);

        g.setFont (gfx::titleFont (17.f));
        g.setColour (col::bone);
        g.drawText ("TONAL BALANCE", 232, 80, 300, 28, Justification::centredLeft, false);
        g.drawText ("TARGET", 32, 416, 200, 26, Justification::centredLeft, false);
        g.drawText ("LOW-END CREST FACTOR", 682, 416, 280, 26, Justification::centredLeft, false);

        const auto tgt = display.target();

        // estado del análisis / del target
        g.setFont (gfx::uiFont (11.f, false));
        g.setColour (col::steelHi);
        String status;
        if (proc.isAnalysing())
            status = "ANALYZING " + String (proc.analysisDone()) + " / " + String (proc.analysisTotal()) + " ...";
        else if (proc.getMessage().isNotEmpty())
            status = proc.getMessage();
        else
            status = tgt.valid ? ("Target: " + tgt.name + (tgt.numFiles > 0 ? "  (" + String (tgt.numFiles) + " reference file(s))" : "")) : "No target: analyzer only. Create one from your own reference songs.";
        g.drawFittedText (status, Rectangle<int> (32, 486, 606, 34), Justification::topLeft, 2);

        g.setColour (col::dim);
        g.setFont (gfx::uiFont (10.f, false));
        g.drawFittedText ("The target is the AVERAGE balance of your reference songs; the blue zone is how much they differ (never narrower than Tolerance). "
                          "Hold a band name in BROAD to solo it.",
                          Rectangle<int> (32, 526, 390, 54), Justification::topLeft, 4);

        // lectura del crest factor
        g.setFont (gfx::uiFont (12.f));
        g.setColour (col::bone);
        const String crestTxt = crestBar.hasValue() ? "NOW  " + String (crestBar.getValue(), 1) + " dB" : "NOW  --";
        g.drawText (crestTxt, 682, 530, 280, 18, Justification::centredLeft, false);
        g.setColour (col::steelHi);
        g.drawText (tgt.valid && tgt.hasCrest ? "TARGET  " + String (tgt.crestMean, 1) + " dB  +/- " + String (jmax (tgt.crestSpread, 1.5f), 1)
                                              : "TARGET  (no crest data in this target)", 682, 550, 280, 18, Justification::centredLeft, false);
        g.setColour (col::dim);
        g.setFont (gfx::uiFont (10.f, false));
        g.drawFittedText ("Peak / RMS of 20-250 Hz over 2 s windows. High = punchy, dynamic low end. Low = squashed.",
                          Rectangle<int> (682, 574, 282, 44), Justification::topLeft, 3);
    }

private:
    void paintHeader (Graphics& g)
    {
        const Rectangle<float> r (0.f, 0.f, (float) W, 62.f);
        g.setGradientFill (ColourGradient (Colour (0xff222327), 0, 0, Colour (0xff0b0b0d), 0, r.getBottom(), false));
        g.fillRect (r);
        g.setTiledImageFill (texture, 0, 0, 0.10f);
        g.fillRect (r);

        const float y0 = 52.f, step = 18.f;
        Path teeth;
        teeth.startNewSubPath (0.f, y0 - 3.f);
        for (float x = 0.f; x < (float) W; x += step)
        {
            teeth.lineTo (x + step * 0.5f, y0 + 10.f);
            teeth.lineTo (x + step, y0 - 3.f);
        }
        teeth.lineTo ((float) W, 0.f);
        teeth.lineTo (0.f, 0.f);
        teeth.closeSubPath();
        g.setColour (Colours::black.withAlpha (0.55f));
        g.fillPath (teeth, AffineTransform::translation (0.f, 2.f));
        g.setGradientFill (ColourGradient (Colour (0xff34353a), 0, 0, Colour (0xff0f0f11), 0, y0 + 10.f, false));
        g.fillPath (teeth);
        g.setColour (col::blood);
        g.fillRect (0.f, y0 - 4.f, (float) W, 1.5f);

        const String name ("LARGARTIXA SOUNDLAB BALANCE");
        const Rectangle<int> tb (28, 4, 760, 50);
        g.setFont (gfx::titleFont (36.f));
        g.setColour (col::blood.withAlpha (0.28f));
        for (auto o : { Point<int> (-2, 0), Point<int> (2, 0), Point<int> (0, -2), Point<int> (0, 2) })
            g.drawText (name, tb.translated (o.x, o.y), Justification::centredLeft, false);
        g.setColour (Colours::black);
        g.drawText (name, tb.translated (2, 3), Justification::centredLeft, false);
        g.setGradientFill (ColourGradient (Colour (0xfff4f5f7), 0, 8, Colour (0xff6e717a), 0, 52, false));
        g.drawText (name, tb, Justification::centredLeft, false);

        g.setFont (gfx::uiFont (12.f));
        g.setColour (col::dim);
        g.drawText ("TONAL BALANCE METER", Rectangle<int> (730, 14, 246, 30), Justification::centredRight, false);
    }

    //---------------------------------------------------------------- vistas
    void setView (int v)
    {
        if (auto* p = proc.apvts.getParameter (ids::view)) p->setValueNotifyingHost (p->convertTo0to1 ((float) v));
        updateViewButtons();
    }
    void updateViewButtons()
    {
        const bool fine = display.isFine();
        broadBtn.setColour (TextButton::buttonColourId, fine ? Colour (0xff25262a) : col::blood);
        fineBtn.setColour (TextButton::buttonColourId, fine ? col::blood : Colour (0xff25262a));
        broadBtn.repaint();  fineBtn.repaint();
    }

    //---------------------------------------------------------------- targets
    void refreshTargetBox()
    {
        const auto cur = display.target().valid ? display.target() : proc.getTarget();
        targetBox.clear (dontSendNotification);
        generics = bal::genericTargets();
        libraryFiles = bal::listLibrary();
        for (int i = 0; i < generics.size(); ++i) targetBox.addItem (generics[(size_t) i].name, 1 + i);
        targetBox.addItem ("No target (analyzer only)", 50);
        if (libraryFiles.size() > 0) targetBox.addSeparator();
        for (int i = 0; i < libraryFiles.size(); ++i) targetBox.addItem (libraryFiles[i].getFileNameWithoutExtension(), 100 + i);

        int sel = 0;
        if (! cur.valid) sel = 50;
        for (int i = 0; i < generics.size() && sel == 0; ++i) if (generics[(size_t) i].name == cur.name) sel = 1 + i;
        for (int i = 0; i < libraryFiles.size() && sel == 0; ++i)
            if (libraryFiles[i].getFileNameWithoutExtension() == File::createLegalFileName (cur.name)) sel = 100 + i;
        if (sel == 0) targetBox.setTextWhenNothingSelected (cur.name);
        targetBox.setSelectedId (sel, dontSendNotification);
    }

    void onTargetSelected()
    {
        const int id = targetBox.getSelectedId();
        if (id >= 1 && id <= (int) generics.size())      proc.setTarget (generics[(size_t) (id - 1)], false);
        else if (id == 50)                               proc.setTarget (bal::TargetData(), false);
        else if (id >= 100 && id - 100 < libraryFiles.size())
        {
            bal::TargetData t;
            if (bal::loadTarget (libraryFiles[id - 100], t)) proc.setTarget (t, false);
        }
    }

    static String audioPattern() { return "*.wav;*.aif;*.aiff;*.flac;*.mp3;*.ogg"; }

    void chooseFiles()
    {
        chooser = std::make_unique<FileChooser> ("Choose your reference songs", File(), audioPattern());
        chooser->launchAsync (FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles | FileBrowserComponent::canSelectMultipleItems,
                              [this] (const FileChooser& fc)
                              {
                                  const auto files = fc.getResults();
                                  if (files.isEmpty()) return;
                                  const String name = files.size() == 1 ? files[0].getFileNameWithoutExtension()
                                                                        : files[0].getParentDirectory().getFileName() + " (" + String (files.size()) + " files)";
                                  proc.startAnalysis (files, name);
                              });
    }

    void chooseFolder()
    {
        chooser = std::make_unique<FileChooser> ("Choose a folder with your reference songs", File());
        chooser->launchAsync (FileBrowserComponent::openMode | FileBrowserComponent::canSelectDirectories,
                              [this] (const FileChooser& fc)
                              {
                                  const auto dir = fc.getResult();
                                  if (! dir.isDirectory()) return;
                                  const auto files = dir.findChildFiles (File::findFiles, true, audioPattern());
                                  proc.startAnalysis (files, dir.getFileName());
                              });
    }

    void timerCallback() override
    {
        display.tick();
        crestBar.tick (display.target());
        updateViewButtons();
        const int lv = proc.libraryVersion.load(), tv = proc.targetVersion.load();
        if (lv != seenLibrary || tv != seenTarget) { seenLibrary = lv;  seenTarget = tv;  refreshTargetBox(); }
        repaint (14, 410, 972, 222);
    }

    BalanceProcessor& proc;
    BalanceLookAndFeel laf;
    Image texture;
    BalanceDisplay display;
    CrestBar crestBar;
    ComboBox targetBox;
    TextButton broadBtn, fineBtn, resetBtn, filesBtn, folderBtn, openBtn;
    ToggleButton holdBtn;
    std::unique_ptr<AudioProcessorValueTreeState::ButtonAttachment> holdAtt;
    std::unique_ptr<Knob> tolK, avgK;
    std::unique_ptr<FileChooser> chooser;
    std::vector<bal::TargetData> generics;
    Array<File> libraryFiles;
    Rectangle<float> displayPanel, targetPanel, crestPanel;
    int seenLibrary = -1, seenTarget = -1;
};

//==============================================================================
BalanceEditor::BalanceEditor (BalanceProcessor& p)
    : AudioProcessorEditor (&p), panel (std::make_unique<MainPanel> (p))
{
    addAndMakeVisible (*panel);
    const double aspect = (double) MainPanel::H / (double) MainPanel::W;
    setResizable (true, true);
    setResizeLimits (700, (int) (700.0 * aspect), 1600, (int) (1600.0 * aspect));
    getConstrainer()->setFixedAspectRatio ((double) MainPanel::W / (double) MainPanel::H);
    setSize (MainPanel::W, MainPanel::H);
}

BalanceEditor::~BalanceEditor() = default;

void BalanceEditor::resized()
{
    panel->setTransform (AffineTransform::scale ((float) getWidth() / (float) MainPanel::W));
    panel->setBounds (0, 0, MainPanel::W, MainPanel::H);
}
