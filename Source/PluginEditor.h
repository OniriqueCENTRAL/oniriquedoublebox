// Onirique DoubleBox — editor
#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "../License/OniriqueThemeButton.h"
#include "ui/OniriqueDA.h"

#include "License/LicenseOverlay.h"
#include "PluginProcessor.h"
#include "ui/Controls.h"
#include "ui/EqDisplay.h"
#include "ui/PresetBrowser.h"
#include "ui/OniriqueBar.h"   // la barre « Nuit » de VOCALBOX
#include "ui/StageDisplay.h"
#include "ui/Theme.h"

namespace onirique
{

/** Four zones, each with one job: the header is which settings are loaded,
    the column on the left is what is done to the voices that ask for it and
    to the sound as a whole, the stage is where and when each voice is heard,
    the column on the right is what else a voice can be put through, and the
    foot is what becomes of the result. */
class DoubleBoxEditor final : public AudioProcessorEditor,
                              private Timer
{
public:
    explicit DoubleBoxEditor (DoubleBoxProcessor&);
    ~DoubleBoxEditor() override;

    void paint (Graphics&) override;
    void resized() override;

    StageDisplay& getStage() noexcept { return stage; }

    /** Turns the preset menu into the field its new name is typed in. */
    void beginSaving();

    /** Opens the preset browser, as a click on the preset's name does. */
    void showBrowser() { browser.open(); }

private:
    using ButtonAttachment = AudioProcessorValueTreeState::ButtonAttachment;
    using SliderAttachment = AudioProcessorValueTreeState::SliderAttachment;

    void timerCallback() override;

    /** Whether any of the manipulations does something as things stand. */
    bool isManipulating() const;

    /** One voice of a row of five, in its own colour when it is in. */
    struct VoiceChip final : Button
    {
        VoiceChip() : Button ({}) {}

        void paintButton (Graphics& g, bool over, bool) override
        {
            const auto r = getLocalBounds().toFloat();
            const auto on = getToggleState();

            g.setColour (on ? colour.withAlpha (0.2f) : sobre::well);
            g.fillRoundedRectangle (r, 7.0f);
            g.setColour (on ? colour : over ? sobre::idle.brighter (0.25f) : sobre::frame);
            g.drawRoundedRectangle (r.reduced (0.5f), 7.0f, 1.0f);
            g.setColour (on ? colour : over ? sobre::ink : sobre::low);
            g.setFont (sobre::text (12.5f));
            g.drawText (getButtonText(), r, Justification::centred, false);
        }

        Colour colour;
    };

    /** What opens the manipulations and folds them away: the whole strip
        when they are folded, their heading when they are open. */
    struct SideTab final : Button
    {
        SideTab() : Button ("Manipulate") {}
        void paintButton (Graphics&, bool over, bool down) override;

        bool open = false, active = false;
    };

    /** Fills the preset menu from what is built in and what is on disk. */
    void refreshPresets();
    void stepPreset (int direction);
    void deleteClicked();

    /** The name of the preset, drawn as a menu is; but what it opens is the
        browser, not a list of its own. */
    struct PresetField final : ComboBox
    {
        void showPopup() override
        {
            // A menu counts as open from the click until it is hidden, and
            // takes no other click meanwhile: there being no menu, it is
            // hidden at once.
            hidePopup();

            if (onOpen != nullptr)
                onOpen();
        }

        std::function<void()> onOpen;
    };

    DoubleBoxProcessor& processor;


    // la barre « Nuit » (presets, IN, A/B, copier/coller, menu ⋯ avec la couleur de l'interface), à la place de l'en-tête

    static constexpr int kBarUnits = 1440;
    static constexpr float kSheetWidth = 1440.0f, kSheetHeight = 720.0f;   // la fenêtre à 100 %

    static Image barSigil();

    onirique::nuit::Bar bar { processor.presets, processor.apvts, "DOUBLEBOX", barSigil(), kBarUnits, 1440 };


    StageDisplay stage;
    EqDisplay eq;

    // The header: presets, the two slots, and bypass.
    TextButton previousButton { "<" }, nextButton { ">" }, saveButton { "SAVE" }, deleteButton { "DELETE" };
    PresetField presetBox;
    PresetBrowser browser;
    Label presetNameEditor;
    StringArray presetNames;
    int deleteArmed = 0;    // ticks left in which a second click deletes

    TextButton slotAButton { "A" }, slotBButton { "B" }, copyButton;
    TextButton bypassButton { "BYPASS" };

    // The column: the pitch and the formant with the voices they are for,
    // how much the doubles wander, and the EQ.
    Knob pitch { "Pitch" }, formant { "Formant" }, drift { "Drift" }, rate { "Rate" };
    VoiceChip applyButtons[dbx::kNumVoices];
    TextButton eqButton { "EQ" }, eqAllButton { "All" }, eqDoublesButton { "Doubles" };
    std::unique_ptr<ParameterAttachment> eqTargetAttachment;

    // The column on the right: what else can be done to a voice, with the
    // voices it is done to.
    Knob harmonics { "Harmonics" }, fm { "FM" }, alternator { "Alternator" }, smear { "Smear" };
    Knob ratio { "Ratio" }, octave { "Octave" }, glide { "Glide" }, stereo { "Stereo" }, spread { "Detune" };
    SideTab sideTab;
    TextButton snapButton { "Snap" };
    ValueField wet { "Dry / wet" };
    VoiceChip manipButtons[dbx::kNumVoices];

    // The foot.
    ValueField doubles { "Doubles" }, width { "Width" }, output { "Output" };

    std::vector<std::unique_ptr<ButtonAttachment>> buttonAttachments;
    std::vector<std::unique_ptr<SliderAttachment>> sliderAttachments;

    //==============================================================================
    /** The description of whatever the pointer is resting on.

        Shown only once the pointer has been still on a control for two full
        seconds. From then on it stays for as long as the pointer is on that
        control, moving or not, and goes when it leaves. */
    struct HoverTip final : Component
    {
        void paint (Graphics& g) override
        {
            getLookAndFeel().drawTooltip (g, text, getWidth(), getHeight());
        }

        String text;
    };

    struct Described
    {
        Component* component;
        String text;
    };

    void describe (std::initializer_list<Component*>, const char* text);
    void updateHoverTip();

    std::vector<Described> described;
    HoverTip hoverTip;
    int resting = -1;           // which of the described, or none
    Point<int> restingAt;
    uint32 restingSince = 0;

    // Last, so that it is destroyed first and drawn over everything else.
    std::unique_ptr<license::Overlay> licenseOverlay;

    onirique::look::ThemeButton themeButton;   // ⋯ : la couleur de l'interface

    int themeSeen = -1;


    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DoubleBoxEditor)
};

} // namespace onirique
