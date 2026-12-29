#include "PluginEditor.h"
#include "ui/OniriqueWindowSize.h"

#include <BinaryData.h>

namespace onirique
{

using namespace theme;

namespace
{
    OniriqueLookAndFeel& sharedLookAndFeel()
    {
        static OniriqueLookAndFeel laf;
        return laf;
    }

    constexpr float kColumn = 256.0f;                     // la colonne de gauche
    constexpr float kSideShut = 60.0f, kSideOpen = 310.0f; // Manipulate, repliée et ouverte
}

DoubleBoxEditor::DoubleBoxEditor (DoubleBoxProcessor& p)
    : AudioProcessorEditor (&p),
      processor (p),
      browser (p),
      stage (p),
      eq (p)
{
    setLookAndFeel (&sharedLookAndFeel());

    auto& state = processor.apvts;

    addAndMakeVisible (stage);
    addAndMakeVisible (eq);

    // Presets.
    for (auto* b : { &previousButton, &nextButton, &saveButton, &deleteButton,
                     &slotAButton, &slotBButton, &copyButton, &eqAllButton, &eqDoublesButton })
    {
        b->getProperties().set ("plain", true);
        addAndMakeVisible (*b);
    }

    previousButton.onClick = [this] { stepPreset (-1); };
    nextButton.onClick = [this] { stepPreset (1); };
    saveButton.onClick = [this] { beginSaving(); };
    deleteButton.onClick = [this] { deleteClicked(); };

    // The preset's name is what opens the browser, where one is chosen.
    presetBox.onOpen = [this] { browser.open(); };
    addAndMakeVisible (presetBox);

    browser.onClose = [this] { refreshPresets(); };
    addChildComponent (browser);

    // The name of a preset being saved is typed where its name is shown.
    // It lies over the menu and looks like it, with the text where the menu
    // had it, so that the name seems to be typed into the menu itself.
    presetNameEditor.getProperties().set ("box", true);
    presetNameEditor.setJustificationType (Justification::centredLeft);
    presetNameEditor.setBorderSize ({ 0, 13, 0, 30 });
    presetNameEditor.setEditable (true);
    presetNameEditor.onTextChange = [this]
    {
        const auto saved = processor.saveUserPreset (presetNameEditor.getText());

        if (saved.isNotEmpty())
            refreshPresets();
    };
    presetNameEditor.onEditorHide = [this] { presetNameEditor.setVisible (false); };
    addChildComponent (presetNameEditor);

    refreshPresets();

    // A and B.
    slotAButton.onClick = [this] { processor.switchToSlot (0); };
    slotBButton.onClick = [this] { processor.switchToSlot (1); };
    copyButton.onClick = [this] { processor.copyToOtherSlot(); };

    const std::pair<Knob*, const char*> knobs[] = { { &pitch, "pitch" }, { &formant, "formant" },
                                                    { &drift, "drift" }, { &rate, "rate" },
                                                    { &harmonics, "harm" }, { &fm, "fm" },
                                                    { &alternator, "alt" }, { &smear, "smear" },
                                                    { &ratio, "ratio" }, { &octave, "octave" },
                                                    { &glide, "glide" }, { &stereo, "stereo" },
                                                    { &spread, "spread" } };

    for (const auto& [knob, id] : knobs)
    {
        knob->attach (state, id);
        addAndMakeVisible (*knob);
    }

    // The voices the pitch and the formant are for, one button each, laid
    // out as the voices are: from the far left to the far right.
    for (int i = 0; i < dbx::kNumVoices; ++i)
    {
        auto& button = applyButtons[i];

        button.setButtonText (voiceTag (i));
        button.colour = StageDisplay::voiceColour (i);
        button.setClickingTogglesState (true);
        buttonAttachments.push_back (std::make_unique<ButtonAttachment> (state, voiceIds (i).shift, button));
        addAndMakeVisible (button);

        // And the same row again on the right, for the manipulations.
        auto& manip = manipButtons[i];

        manip.setButtonText (voiceTag (i));
        manip.colour = StageDisplay::voiceColour (i);
        manip.setClickingTogglesState (true);
        buttonAttachments.push_back (std::make_unique<ButtonAttachment> (state, voiceIds (i).manip, manip));
        addAndMakeVisible (manip);
    }

    const std::pair<TextButton*, const char*> buttons[] = { { &bypassButton, "bypass" }, { &eqButton, "eq_on" },
                                                            { &snapButton, "snap" } };

    for (const auto& [button, id] : buttons)
    {
        button->setClickingTogglesState (true);
        buttonAttachments.push_back (std::make_unique<ButtonAttachment> (state, id, *button));
        addAndMakeVisible (*button);
    }

    // The manipulations are folded away until they are used.
    sideTab.onClick = [this]
    {
        sideTab.open = ! sideTab.open;
        resized();
        repaint();
    };
    sideTab.open = isManipulating();
    addAndMakeVisible (sideTab);

    // All and doubles are the two halves of one switch.
    eqTargetAttachment = std::make_unique<ParameterAttachment> (*state.getParameter ("eq_target"), [this] (float value)
    {
        eqAllButton.setToggleState (value < 0.5f, dontSendNotification);
        eqDoublesButton.setToggleState (value >= 0.5f, dontSendNotification);
    });

    eqAllButton.onClick = [this] { eqTargetAttachment->setValueAsCompleteGesture (0.0f); };
    eqDoublesButton.onClick = [this] { eqTargetAttachment->setValueAsCompleteGesture (1.0f); };
    eqTargetAttachment->sendInitialUpdate();

    const std::pair<ValueField*, const char*> fields[] = { { &doubles, "doubles" }, { &width, "width" }, { &output, "out" },
                                                           { &wet, "wet" } };

    for (const auto& [field, id] : fields)
    {
        sliderAttachments.push_back (std::make_unique<SliderAttachment> (state, id, *field));
        addAndMakeVisible (*field);
    }

    // What each control does, for a pointer that rests on it. A control that
    // lies on another is described after it, and so found first.
    for (const auto& [component, text] : stage.getDescriptions())
        describe ({ component }, text);

    describe ({ &presetBox }, "Presets : ouvre le navigateur, où les presets se filtrent par origine et par type de son.");
    describe ({ &previousButton, &nextButton }, "Le preset d'avant, le preset d'après, parmi ceux que laissent les filtres du navigateur.");
    describe ({ &saveButton }, "Enregistre les réglages comme un preset à toi : tape son nom, puis Entrée.");
    describe ({ &deleteButton }, "Supprime le preset affiché, si c'est l'un des tiens. Il demande une confirmation.");
    describe ({ &slotAButton, &slotBButton }, "A et B : deux réglages côte à côte, pour comparer.");
    describe ({ &copyButton }, "Copie les réglages qu'on écoute dans l'autre slot.");
    describe ({ &bypassButton }, "Bypass : l'entrée telle qu'elle est arrivée, avec le même retard que le plugin.");
    describe ({ &pitch }, "Pitch : monte ou descend les voix auxquelles il est donné, en demi-tons, en gardant leurs voyelles.");
    describe ({ &formant }, "Formant : déplace les voyelles des voix auxquelles il est donné, plus graves ou plus fines, en gardant leur hauteur.");
    describe ({ &applyButtons[0], &applyButtons[1], &applyButtons[2], &applyButtons[3], &applyButtons[4] },
              "Apply to : les voix qui reçoivent le pitch et le formant, de l'extrême gauche à l'extrême droite.");
    describe ({ &drift }, "Drift : de combien les doubles dérivent en hauteur et en temps, chacun de son côté, comme une seconde prise.");
    describe ({ &rate }, "Rate : la vitesse à laquelle les doubles dérivent.");
    describe ({ &eqButton }, "EQ en marche ou à l'arrêt.");
    describe ({ &eqAllButton }, "All : l'EQ traite toutes les voix.");
    describe ({ &eqDoublesButton }, "Doubles : l'EQ ne traite que les quatre doubles et laisse la voix du centre telle quelle.");
    describe ({ &eq }, "Un plateau grave et un plateau aigu. Glisse un point de gauche à droite pour sa fréquence, de haut en bas pour son gain. Double-clic : gain à zéro.");
    describe ({ &doubles }, "Doubles : le niveau des quatre doubles ensemble.");
    describe ({ &width }, "Width : l'écart entre les voix. À 0, elles sont toutes au centre.");
    describe ({ &output }, "Out : le niveau de tout ce qui sort.");
    describe ({ &sideTab }, "Manipulate : ouvre ou replie les réglages qui transforment les voix choisies.");
    describe ({ &harmonics }, "Harmonics : fait glisser les harmoniques de la voix vers l'aigu ou vers le grave sans changer sa hauteur. Le timbre devient métallique, creux ou nasal.");
    describe ({ &fm }, "FM : chaque cycle de la voix est lu avec une oscillation à sa propre hauteur. Ça ajoute du grain, puis un côté robot, sans changer la note.");
    describe ({ &alternator }, "Alternator : un cycle sur deux est baissé, puis retourné. À fond, la voix sonne une octave plus bas, creuse.");
    describe ({ &smear }, "Smear : les cycles sont pris de plus en plus loin en arrière, au hasard. Les attaques et les consonnes se fondent en nappe.");
    describe ({ &ratio }, "Ratio : ce qui reste de la mélodie chantée. À 100 % la voix la suit, à 0 % elle tient une seule note (robot), au-delà elle l'exagère, en négatif elle l'inverse.");
    describe ({ &octave }, "Octave : déplace la voix d'octaves entières, vers le bas ou vers le haut, en gardant ses voyelles.");
    describe ({ &glide }, "Glide : le temps que met la voix pour rejoindre une nouvelle note. Elle glisse d'une note à l'autre au lieu de sauter.");
    describe ({ &stereo }, "Stereo : un cycle de la voix part à gauche, le suivant à droite. La voix s'élargit, et reste entière en mono.");
    describe ({ &spread }, "Detune : désaccorde en plus les voix manipulées, celles de gauche vers le bas et celles de droite vers le haut.");
    describe ({ &snapButton }, "Snap : Harmonics ne glisse plus que par harmoniques entières, pour un timbre net plutôt que métallique.");
    describe ({ &wet }, "Dry / wet : entre les voix manipulées telles qu'elles arrivent (dry) et avec tout ce qui leur est fait (wet).");
    describe ({ &manipButtons[0], &manipButtons[1], &manipButtons[2], &manipButtons[3], &manipButtons[4] },
              "Apply to : les voix qui passent par les quatre manipulations, de l'extrême gauche à l'extrême droite.");
    hoverTip.setInterceptsMouseClicks (false, false);
    hoverTip.setAlwaysOnTop (true);
    addChildComponent (hoverTip);

    setResizable (true, true);
    setResizeLimits (1160, 580, 2300, 1250);
    // taille d'ouverture : la règle commune des plugins ONIRIQUE (ui/OniriqueWindowSize.h)
    const auto opening = onirique::window::openingSize ({}, "ONIRIQUE DOUBLEBOX", { 1440, 720 }, { 1160, 580 }, { 2300, 1250 });
    setSize (opening.x, opening.y);

    timerCallback();
    // la barre « Nuit » à la place de l'ancien en-tête (ses boutons restent, cachés : la barre fait leur travail)
    addAndMakeVisible (bar);
    bar.onThemeChanged = [this] { themeSeen = -1; };
    for (auto* c : std::initializer_list<Component*> { &previousButton, &nextButton, &saveButton, &deleteButton, &presetBox,
                                                      &presetNameEditor, &slotAButton, &slotBButton, &copyButton, &bypassButton })
        c->setVisible (false);

    // The licence pill and the activation page, over everything else.
    licenseOverlay = std::make_unique<license::Overlay> ("ONIRIQUE DOUBLEBOX", processor.license);
    addAndMakeVisible (*licenseOverlay);
    bar.setLicenceAction ([this] { licenseOverlay->openPage(); });
    resized();

    startTimerHz (30);
}

DoubleBoxEditor::~DoubleBoxEditor()
{
    onirique::window::rememberOnThisComputer ("ONIRIQUE DOUBLEBOX", getWidth(), getHeight());
    setLookAndFeel (nullptr);
}

Image DoubleBoxEditor::barSigil()
{
    return ImageCache::getFromMemory (BinaryData::sigil_png, BinaryData::sigil_pngSize);
}

//==============================================================================
void DoubleBoxEditor::refreshPresets()
{
    // What the two arrows step through: the presets the browser is narrowed to.
    presetNames = processor.getFilteredPresets();
}

void DoubleBoxEditor::stepPreset (int direction)
{
    if (presetNames.isEmpty())
        return;

    const auto count = presetNames.size();
    const auto current = presetNames.indexOf (processor.getPresetName());
    const auto next = current < 0 ? 0 : (current + direction + count) % count;

    processor.loadPreset (presetNames[next]);
}

void DoubleBoxEditor::beginSaving()
{
    const auto current = processor.getPresetName();

    presetNameEditor.setText ({}, dontSendNotification);
    presetNameEditor.setVisible (true);
    presetNameEditor.showEditor();

    // The name on show is there, selected: Enter keeps it, typing replaces
    // it, Escape gives up. A stock preset's name comes back with "(user)".
    if (auto* editor = presetNameEditor.getCurrentTextEditor())
    {
        // Where the menu wrote it: the same inset, on the middle line.
        editor->setBorder ({ 0, 13, 0, 30 });
        editor->setIndents (0, 0);
        editor->setJustification (Justification::centredLeft);
        editor->setText (current, false);
        editor->selectAll();
    }
}

void DoubleBoxEditor::deleteClicked()
{
    // Deleting is for good, so it takes two clicks: the first asks.
    if (deleteArmed == 0)
    {
        deleteArmed = 90;
        return;
    }

    deleteArmed = 0;
    processor.deleteUserPreset (processor.getPresetName());
    refreshPresets();
}

void DoubleBoxEditor::timerCallback()
{
    // la couleur de l'interface (menu ⋯, ou changée dans un autre plugin ONIRIQUE) : tout se redessine
    if (onirique::look::changedSince (themeSeen))
    {
        // les menus, champs et boutons reprennent la nouvelle couleur tout de suite
        if (auto* lf = dynamic_cast<onirique::theme::OniriqueLookAndFeel*> (&getLookAndFeel())) { lf->applyColours(); sendLookAndFeelChange(); }
        std::function<void (juce::Component&)> all = [&all] (juce::Component& k) { k.repaint(); for (auto* ch : k.getChildren()) all (*ch); };
        all (*this);
    }
    // What a preset, the other slot or the host may have changed under us.
    const auto name = processor.getPresetName();

    if (presetBox.getText() != name)
        presetBox.setText (name, dontSendNotification);

    if (browser.isVisible())
        browser.repaint();

    if (deleteArmed > 0)
        --deleteArmed;

    deleteButton.setEnabled (processor.isUserPreset (name));
    deleteButton.setButtonText (deleteArmed > 0 ? "SURE ?" : "DELETE");
    deleteButton.setToggleState (deleteArmed > 0, dontSendNotification);

    const auto slot = processor.getActiveSlot();

    slotAButton.setToggleState (slot == 0, dontSendNotification);
    slotBButton.setToggleState (slot == 1, dontSendNotification);
    copyButton.setButtonText (slot == 0 ? "A > B" : "B > A");

    // With the EQ off, what it would have been for is of no account.
    const auto eqOn = eqButton.getToggleState();

    for (auto* b : { &eqAllButton, &eqDoublesButton })
        b->setAlpha (eqOn ? 1.0f : 0.4f);

    // The rate is that of a wander there may be none of.
    rate.setAlpha (drift.slider.getValue() > 0.0 ? 1.0f : 0.4f);

    if (const auto active = isManipulating(); active != sideTab.active)
    {
        sideTab.active = active;
        sideTab.repaint();
    }

    eq.repaint();
    updateHoverTip();

}

void DoubleBoxEditor::describe (std::initializer_list<Component*> components, const char* text)
{
    // The descriptions are written in French, accents and all.
    for (auto* c : components)
        described.push_back ({ c, String::fromUTF8 (text) });
}

void DoubleBoxEditor::updateHoverTip()
{
    const auto now = Time::getMillisecondCounter();
    const auto at = getMouseXYRelative();

    // Only while the pointer is over this window with no button held.
    auto* under = Desktop::getInstance().getMainMouseSource().getComponentUnderMouse();
    const auto here = under != nullptr && (under == this || isParentOf (under))
                      && ! ModifierKeys::currentModifiers.isAnyMouseButtonDown();

    int over = -1;

    // Nothing under the browser is being pointed at.
    if (here && ! browser.isVisible())
        for (int i = 0; i < (int) described.size(); ++i)
            if (auto* c = described[(size_t) i].component; c->isShowing() && getLocalArea (c, c->getLocalBounds()).contains (at))
                over = i;

    // Leaving the control takes the description away, and starts the wait
    // for the next one.
    if (over != resting)
    {
        resting = over;
        restingAt = at;
        restingSince = now;
        hoverTip.setVisible (false);
        return;
    }

    // Once it is there it stays for as long as the pointer is on the
    // control, moving or not.
    if (resting < 0 || hoverTip.isVisible())
        return;

    // Until then, any movement starts the two seconds again.
    if (at.getDistanceFrom (restingAt) > 3)
    {
        restingAt = at;
        restingSince = now;
        return;
    }

    if (now - restingSince < 2000)
        return;

    const auto& text = described[(size_t) resting].text;

    hoverTip.text = text;
    hoverTip.setBounds (getLookAndFeel().getTooltipBounds (text, at, getLocalBounds().reduced (6)));
    hoverTip.setVisible (true);
    hoverTip.toFront (false);
    hoverTip.repaint();
}

bool DoubleBoxEditor::isManipulating() const
{
    for (const auto* id : { "harm", "fm", "alt", "smear", "octave", "glide", "stereo", "spread" })
        if (std::abs (processor.apvts.getRawParameterValue (id)->load()) > 0.005f)
            return true;

    return std::abs (processor.apvts.getRawParameterValue ("ratio")->load() - 100.0f) > 0.005f;
}

void DoubleBoxEditor::SideTab::paintButton (Graphics& g, bool over, bool)
{
    const auto r = getLocalBounds().toFloat();
    const auto colour = over ? Colours::white : sobre::ink;
    const auto cx = open ? r.getRight() - 28.0f : r.getCentreX() + 3.0f, k = open ? -1.0f : 1.0f;

    Path arrow;
    arrow.startNewSubPath (cx + 3.0f * k, 28.0f);
    arrow.lineTo (cx - 3.0f * k, 34.0f);
    arrow.lineTo (cx + 3.0f * k, 40.0f);
    g.setColour (colour);
    g.strokePath (arrow, PathStrokeType (1.8f, PathStrokeType::curved, PathStrokeType::rounded));

    const auto state = active ? "on" : "off";
    const auto stateColour = active ? sobre::accent() : sobre::dim;

    if (open)
    {
        sobre::write (g, "Manipulate", 20.0f, 39.0f, sobre::text (15.0f), colour, Justification::left);
        sobre::write (g, state, 104.0f, 39.0f, sobre::text (13.0f), stateColour, Justification::left);
        return;
    }

    Graphics::ScopedSaveState saved (g);
    g.addTransform (AffineTransform::rotation (-MathConstants<float>::halfPi).translated (r.getCentreX() + 5.0f, r.getCentreY() + 50.0f));
    sobre::write (g, "Manipulate", 0.0f, 0.0f, sobre::text (15.0f), colour, Justification::left);
    sobre::write (g, state, 84.0f, 0.0f, sobre::text (13.0f), stateColour, Justification::left);
}

void DoubleBoxEditor::paint (Graphics& g)
{
    sobre::backdrop (g, getLocalBounds().toFloat());

    const sobre::Sheet sheet (*this, kSheetWidth, kSheetHeight);
    Graphics::ScopedSaveState state (g);
    g.addTransform (sheet.transform());

    const auto dy = sheet.dy();
    const auto side = sheet.width - (sideTab.open ? kSideOpen : kSideShut);

    // The column: what is done to the chosen voices, how the doubles move,
    // and the EQ.
    sobre::vline (g, kColumn, 52.0f, sheet.height);
    sobre::write (g, "Pitch and formant", 24.0f, 86.0f, sobre::text (14.0f), sobre::dim, Justification::left);
    sobre::write (g, "Applies to", 24.0f, 256.0f, sobre::text (13.0f), sobre::dim, Justification::left);
    sobre::hline (g, 24.0f, 234.0f, 318.0f);
    sobre::hline (g, 24.0f, 234.0f, 466.0f);

    // Manipulate, on the right.
    g.setColour (onirique::look::tint (0xff141114));
    g.fillRect (side, 52.0f, sheet.width - side, sheet.height - 52.0f);
    sobre::vline (g, side, 52.0f, sheet.height);

    if (sideTab.open)
    {
        sobre::hline (g, side + 20.0f, sheet.width - 20.0f, 492.0f);
        sobre::write (g, "Dry / wet", side + 124.0f, 534.0f, sobre::text (13.0f), sobre::dim, Justification::left);
        sobre::write (g, "Applies to", side + 20.0f, 586.0f, sobre::text (13.0f), sobre::dim, Justification::left);
    }

    // The foot of the stage, beside the voice in hand.
    const std::pair<const char*, float> names[] = { { "Doubles", 562.0f }, { "Width", 602.0f }, { "Output", 642.0f } };

    for (const auto& [name, y] : names)
        sobre::write (g, name, side - 176.0f, y + dy, sobre::text (13.0f), sobre::dim, Justification::left);
}

void DoubleBoxEditor::resized()
{
    const sobre::Sheet sheet (*this, kSheetWidth, kSheetHeight);

    // la barre en haut, la pastille de licence à sa place dans la barre
    bar.setPillWidth (licenseOverlay != nullptr ? licenseOverlay->pillWidth() : 0);
    bar.place (sheet.scale, getLocalBounds());
    if (licenseOverlay != nullptr)
        licenseOverlay->fit (getLocalBounds(), sheet.scale, bar.getPillArea(), Justification::centredRight);

    // The browser lies over everything under the header.
    browser.setBounds (getLocalBounds().withTrimmedTop (roundToInt (52.0f * sheet.scale)).reduced (14, 12));

    const auto dy = sheet.dy();
    const auto side = sheet.width - (sideTab.open ? kSideOpen : kSideShut);

    auto chips = [&sheet] (auto& buttons, float x, float y, float width)
    {
        const auto each = (width - 24.0f) / (float) dbx::kNumVoices;

        for (int i = 0; i < dbx::kNumVoices; ++i)
            sheet.put (buttons[i], x + (float) i * (each + 6.0f), y, each, 28.0f);
    };

    // The column.
    pitch.place (sheet, 78.0f, 166.0f, 32.0f, 13.5f);
    formant.place (sheet, 180.0f, 166.0f, 32.0f, 13.5f);
    chips (applyButtons, 24.0f, 266.0f, 210.0f);
    drift.place (sheet, 78.0f, 396.0f, 25.0f);
    rate.place (sheet, 180.0f, 396.0f, 25.0f);
    sheet.put (eqButton, 24.0f, 484.0f, 44.0f, 30.0f);
    sheet.put (eqAllButton, 78.0f, 484.0f, 76.0f, 30.0f);
    sheet.put (eqDoublesButton, 158.0f, 484.0f, 76.0f, 30.0f);
    sheet.put (eq, 14.0f, 520.0f, 230.0f, 166.0f + dy);

    // The stage and the voice in hand, between the two.
    sheet.put (stage, kColumn + 12.0f, 64.0f, side - kColumn - 24.0f, sheet.height - 72.0f);
    sheet.put (doubles, side - 104.0f, 543.0f + dy, 86.0f, 30.0f);
    sheet.put (width, side - 104.0f, 583.0f + dy, 86.0f, 30.0f);
    sheet.put (output, side - 104.0f, 623.0f + dy, 86.0f, 30.0f);

    // Manipulate: what is done to the sound of a voice, how it follows the
    // one it copies, and where it is put.
    sheet.put (sideTab, side, 52.0f, sheet.width - side, sideTab.open ? 62.0f : sheet.height - 52.0f);

    Knob* const dials[3][3] = { { &harmonics, &fm, &alternator }, { &ratio, &octave, &glide }, { &smear, &stereo, &spread } };

    for (int row = 0; row < 3; ++row)
        for (int column = 0; column < 3; ++column)
        {
            dials[row][column]->setVisible (sideTab.open);
            dials[row][column]->place (sheet, side + 60.0f + 95.0f * (float) column, 178.0f + 120.0f * (float) row, 22.0f);
        }

    for (auto* c : std::initializer_list<Component*> { &snapButton, &wet })
        c->setVisible (sideTab.open);

    for (auto& button : manipButtons)
        button.setVisible (sideTab.open);

    sheet.put (snapButton, side + 20.0f, 514.0f, 84.0f, 30.0f);
    sheet.put (wet, side + 200.0f, 514.0f, 90.0f, 30.0f);
    chips (manipButtons, side + 20.0f, 596.0f, 270.0f);
}

} // namespace onirique
