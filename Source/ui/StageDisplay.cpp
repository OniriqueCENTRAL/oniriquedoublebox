#if __has_include ("ui/OniriqueTheme.h")
 #include "ui/OniriqueTheme.h"
#elif __has_include ("UI/OniriqueTheme.h")
 #include "UI/OniriqueTheme.h"
#elif __has_include ("OniriqueTheme.h")
 #include "OniriqueTheme.h"
#elif __has_include ("../License/OniriqueTheme.h")
 #include "../License/OniriqueTheme.h"
#elif __has_include ("../../License/OniriqueTheme.h")
 #include "../../License/OniriqueTheme.h"
#else
 #include "License/OniriqueTheme.h"
#endif
#include "StageDisplay.h"

namespace onirique
{

using namespace theme;

namespace
{
    constexpr float kPointRadius = 13.0f;
    constexpr int kPanelHeight = 196;

    // The range of a voice's level, which is the height of the stage.
    constexpr float kTopDb = 6.0f;
    constexpr float kBottomDb = -36.0f;

    // Room kept inside the plot, so that a voice at the far side still has
    // its values beside it.
    constexpr float kInsetX = 76.0f;

    const Colour kVoiceColours[dbx::kNumVoices] = { Colour (0xffa98bff), Colour (0xff4fd0dd), Colour (0xffffffff),
                                                    Colour (0xffffb050), Colour (0xffff5fa8) };

    /** A number that says which way it goes, without decimals it has no use for. */
    String signedText (float value)
    {
        const auto whole = std::abs (value - std::round (value)) < 0.005f;
        return (value > 0.0f ? "+" : "") + (whole ? String (roundToInt (value)) : String (value, 2));
    }
}

Colour StageDisplay::voiceColour (int voice)
{
    return isPositiveAndBelow (voice, dbx::kNumVoices) ? kVoiceColours[voice] : ember;
}

//==============================================================================
/** The small drawn buttons of the panel. */
class IconButton final : public Button
{
public:
    enum class Icon { power, previous, next };

    explicit IconButton (Icon i) : Button ({}), icon (i) {}

    Colour accent { ember };

    void paintButton (Graphics& g, bool over, bool down) override
    {
        const auto bounds = getLocalBounds().toFloat();
        const auto centre = bounds.getCentre();
        const auto r = jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f;
        const auto lit = getToggleState() || down;

        auto colour = lit ? accent : (over ? Colours::white : sobre::dim);
        colour = colour.withMultipliedAlpha (isEnabled() ? 1.0f : 0.3f);

        const PathStrokeType stroke (1.6f, PathStrokeType::curved, PathStrokeType::rounded);
        Path p;

        if (icon == Icon::power)
        {
            // The one button with a rim, as the main switch of the voice.
            g.setColour (sobre::well);
            g.fillEllipse (bounds.reduced (1.0f));
            g.setColour (colour);
            g.drawEllipse (bounds.reduced (1.0f), 1.6f);

            const auto a = r * 0.36f;
            p.addCentredArc (centre.x, centre.y + a * 0.1f, a, a, 0.0f, 0.75f, MathConstants<float>::twoPi - 0.75f, true);
            p.startNewSubPath (centre.x, centre.y - a * 1.3f);
            p.lineTo (centre.x, centre.y - a * 0.15f);
        }
        else
        {
            const auto a = r * 0.34f * (icon == Icon::next ? 1.0f : -1.0f);
            p.startNewSubPath (centre.x - a * 0.5f, centre.y - std::abs (a));
            p.lineTo (centre.x + a * 0.5f, centre.y);
            p.lineTo (centre.x - a * 0.5f, centre.y + std::abs (a));
        }

        g.setColour (colour);
        g.strokePath (p, stroke);
    }

private:
    Icon icon;
};

/** Everything about a voice, under the stage: whether it is heard, how late,
    how far out of tune, how loud and where, and whether the pitch and the
    formant are for it.

    For one voice it carries that voice's values. For several it shows those
    of the one clicked last and moves them all together: each dial by the same
    amount for every voice, the two switches alike. */
class StageDisplay::VoicePanel final : public Component
{
public:
    explicit VoicePanel (AudioProcessorValueTreeState& s) : state (s)
    {
        for (auto* b : { &power, &previous, &next })
            addAndMakeVisible (*b);

        power.onClick = [this] { toggle (&VoiceIds::on); };

        previous.onClick = [this] { if (onStep != nullptr) onStep (-1); };
        next.onClick = [this] { if (onStep != nullptr) onStep (1); };

        controls[0].knob = &delay;
        controls[1].knob = &detune;
        controls[2].knob = &level;
        controls[3].knob = &pan;

        for (auto& control : controls)
        {
            auto* c = &control;

            addAndMakeVisible (*c->knob);

            auto& slider = c->knob->slider;
            slider.onDragStart = [this, c] { c->dragging = true; begin (*c); };
            slider.onDragEnd = [this, c] { end (*c); c->dragging = false; };
            slider.onValueChange = [this, c]
            {
                // A wheel, a typed value or a double click is a whole gesture
                // of its own.
                if (c->dragging)
                {
                    apply (*c);
                }
                else
                {
                    begin (*c);
                    apply (*c);
                    end (*c);
                }

                c->knob->updateText();
            };
        }

    }

    /** What the panel now stands for. primary is the voice it shows. */
    void setVoices (const std::vector<int>& selection, int primaryVoice)
    {
        voices = selection;
        primary = primaryVoice;

        const auto several = voices.size() > 1;
        const auto colour = voiceColour (primary);

        for (int i = 0; i < kNumControls; ++i)
        {
            // Detune and pan turn about their middle; delay and level do not.
            if (auto* p = state.getParameter (idFor (primary, i)))
                controls[i].knob->speak (*p, i == 1 || i == 3);

            controls[i].knob->setAccent (colour);
        }

        for (auto* b : { &power, &previous, &next })
            b->accent = colour;

        title = several ? String ("Several voices") : sobre::sentence (voiceName (primary)) + " voice";
        caption = several ? String ((int) voices.size()) + " selected"
                          : String (primary == dbx::kCentreVoice ? "the voice itself"
                                    : std::abs (primary - dbx::kCentreVoice) == 1 ? "inner double" : "outer double");

        refresh (true);
        repaint();
    }

    /** Follows the parameters, which automation, a preset or a drag on the
        stage may have moved. */
    void refresh (bool force = false)
    {
        const auto ids = voiceIds (primary);
        const auto on = real (ids.on) > 0.5f;

        power.setToggleState (on, dontSendNotification);

        for (int i = 0; i < kNumControls; ++i)
        {
            auto& c = controls[i];

            c.knob->setAlpha (on ? 1.0f : 0.4f);

            if (c.dragging)
                continue;

            if (auto* p = state.getParameter (idFor (primary, i)))
            {
                if (force || std::abs ((double) p->getValue() - c.knob->slider.getValue()) > 1.0e-6)
                {
                    c.knob->slider.setValue (p->getValue(), dontSendNotification);
                    c.knob->updateText();
                }
            }
        }
    }

    void paint (Graphics& g) override
    {
        sobre::write (g, title, 90.0f, kMiddle - 4.0f, sobre::text (17.0f), sobre::ink, Justification::left);
        sobre::write (g, caption, 90.0f, kMiddle + 16.0f, sobre::text (12.5f), sobre::dim, Justification::left);
    }

    void resized() override
    {
        const sobre::Sheet sheet (*this, (float) getWidth(), (float) getHeight());

        power.setBounds (Rectangle<int> (36, 36).withCentre ({ 60, (int) kMiddle }));
        previous.setBounds (86, (int) kMiddle + 24, 26, 26);
        next.setBounds (114, (int) kMiddle + 24, 26, 26);

        // The dials share what the name and the fields at the end leave.
        const auto left = 220.0f, right = (float) getWidth() - 184.0f;
        const auto step = jmin (132.0f, (right - left) / (float) kNumControls);
        auto x = left + step * 0.5f;

        for (auto& c : controls)
        {
            c.knob->place (sheet, x, kMiddle + 4.0f, 30.0f, 13.5f);
            x += step;
        }
    }

    std::function<void (int)> onStep;

    std::vector<std::pair<Component*, const char*>> getDescriptions()
    {
        return { { &power, "Marche / arrêt : si cette voix s'entend ou non. Avec plusieurs voix sélectionnées, toutes." },
                 { &delay, "Delay : le retard de la voix sur celle du centre, en millisecondes." },
                 { &detune, "Detune : de combien la voix est désaccordée, en cents. Quelques cents d'un côté ou de l'autre, c'est ce qui fait un double." },
                 { &level, "Level : le volume de la voix. Pareil que glisser son point de haut en bas." },
                 { &pan, "Pan : où la voix s'entend, de gauche à droite. Pareil que glisser son point de gauche à droite." },
                 { &previous, "La voix à gauche." },
                 { &next, "La voix à droite." } };
    }

private:
    static constexpr int kNumControls = 4;
    static constexpr float kMiddle = 90.0f;   // the line the panel is drawn about

    struct Control
    {
        Knob* knob = nullptr;
        std::vector<float> starts;  // where each voice was when the dial was taken
        float leadStart = 0.0f;
        bool dragging = false;
    };

    static String idFor (int voice, int control)
    {
        const auto ids = voiceIds (voice);
        return control == 0 ? ids.delay : control == 1 ? ids.detune : control == 2 ? ids.level : ids.pan;
    }

    int indexOf (const Control& c) const { return (int) (&c - controls); }

    float real (const String& id) const { return state.getRawParameterValue (id)->load(); }

    void set (const String& id, float value)
    {
        if (auto* p = state.getParameter (id))
            p->setValueNotifyingHost (p->convertTo0to1 (p->getNormalisableRange().snapToLegalValue (value)));
    }

    /** One of the two switches, for every voice the panel stands for: all of
        them go the way the one on show goes. */
    void toggle (String VoiceIds::* which)
    {
        const auto value = real (voiceIds (primary).*which) > 0.5f ? 0.0f : 1.0f;

        for (const auto voice : voices)
        {
            if (auto* p = state.getParameter (voiceIds (voice).*which))
            {
                p->beginChangeGesture();
                p->setValueNotifyingHost (value);
                p->endChangeGesture();
            }
        }

        refresh();
    }

    void begin (Control& c)
    {
        const auto which = indexOf (c);

        c.starts.clear();
        c.leadStart = real (idFor (primary, which));

        for (const auto voice : voices)
        {
            c.starts.push_back (real (idFor (voice, which)));

            if (auto* p = state.getParameter (idFor (voice, which)))
                p->beginChangeGesture();
        }
    }

    void apply (Control& c)
    {
        const auto which = indexOf (c);
        auto* lead = state.getParameter (idFor (primary, which));

        if (lead == nullptr || c.starts.size() != voices.size())
            return;

        // Milliseconds, cents, dB or pan: every voice moves by as much as
        // the one on show has.
        const auto moved = lead->convertFrom0to1 ((float) c.knob->slider.getValue()) - c.leadStart;

        for (size_t i = 0; i < voices.size(); ++i)
            set (idFor (voices[i], which), c.starts[i] + moved);
    }

    void end (Control& c)
    {
        for (const auto voice : voices)
            if (auto* p = state.getParameter (idFor (voice, indexOf (c))))
                p->endChangeGesture();
    }

    AudioProcessorValueTreeState& state;
    std::vector<int> voices { dbx::kCentreVoice };
    int primary = dbx::kCentreVoice;

    IconButton power { IconButton::Icon::power }, previous { IconButton::Icon::previous }, next { IconButton::Icon::next };
    String title, caption;
    Knob delay { "Delay" }, detune { "Detune" }, level { "Level" }, pan { "Pan" };
    Control controls[kNumControls];
};

//==============================================================================
StageDisplay::StageDisplay (DoubleBoxProcessor& p) : processor (p)
{
    panel = std::make_unique<VoicePanel> (processor.apvts);
    panel->onStep = [this] (int direction)
    {
        select ((selected + direction + dbx::kNumVoices) % dbx::kNumVoices);
    };
    addAndMakeVisible (*panel);

    select (selected);
    startTimerHz (30);
}

StageDisplay::~StageDisplay() = default;

std::vector<std::pair<Component*, const char*>> StageDisplay::getDescriptions()
{
    std::vector<std::pair<Component*, const char*>> all {
        { this, "Les cinq voix : la voix elle-même au centre, deux doubles de chaque côté. "
                "Glisse un point de gauche à droite pour son pan, de haut en bas pour son volume. Molette : désaccord. "
                "Double-clic : marche / arrêt. Clic droit : retour au départ. "
                "Ctrl ou Maj + clic, ou un cadre tracé dans le vide, en sélectionne plusieurs." },
        { panel.get(), "Tout ce qui concerne la voix sélectionnée. Avec plusieurs, chaque potard les déplace toutes de la même quantité." } };

    for (auto& d : panel->getDescriptions())
        all.push_back (d);

    return all;
}

void StageDisplay::resized()
{
    auto bounds = getLocalBounds();

    panel->setBounds (bounds.removeFromBottom (kPanelHeight));
    plot = bounds.toFloat().withTrimmedLeft (48.0f).withTrimmedTop (20.0f).withTrimmedRight (20.0f).withTrimmedBottom (62.0f);
}

void StageDisplay::timerCallback()
{
    for (int i = 0; i < dbx::kNumVoices; ++i)
        shownLevel[(size_t) i] = jmax (processor.getVoiceLevel (i), shownLevel[(size_t) i] * 0.86f);

    panel->refresh();
    repaint (getLocalBounds().withTrimmedBottom (kPanelHeight));
}

//==============================================================================
void StageDisplay::select (int voice)
{
    inSelection.fill (false);

    selected = jlimit (0, dbx::kNumVoices - 1, voice);
    inSelection[(size_t) selected] = true;

    selectionChanged();
}

void StageDisplay::setSelected (int voice, bool shouldBeSelected)
{
    if (! isPositiveAndBelow (voice, dbx::kNumVoices))
        return;

    inSelection[(size_t) voice] = shouldBeSelected;

    if (shouldBeSelected)
        selected = voice;

    selectionChanged();
}

void StageDisplay::selectionChanged()
{
    std::vector<int> voices;

    for (int i = 0; i < dbx::kNumVoices; ++i)
        if (inSelection[(size_t) i])
            voices.push_back (i);

    // The panel reads from the voice clicked last, as long as it is still one
    // of those selected; with none selected, that voice stays in it alone.
    if (voices.empty() && ! framing)
    {
        inSelection[(size_t) selected] = true;
        voices.push_back (selected);
    }
    else if (! voices.empty() && ! isSelected (selected))
    {
        selected = voices.front();
    }

    if (! voices.empty() && (voices != shownVoices || selected != shownPrimary))
    {
        shownVoices = voices;
        shownPrimary = selected;
        panel->setVoices (voices, selected);
    }

    repaint();
}

std::vector<int> StageDisplay::withSelection (int voice) const
{
    if (! isSelected (voice))
        return { voice };

    std::vector<int> voices;

    for (int i = 0; i < dbx::kNumVoices; ++i)
        if (inSelection[(size_t) i])
            voices.push_back (i);

    return voices;
}

//==============================================================================
float StageDisplay::xForPan (float pan) const
{
    return plot.getX() + kInsetX + (pan + 100.0f) / 200.0f * (plot.getWidth() - 2.0f * kInsetX);
}

float StageDisplay::panForX (float x) const
{
    return (x - plot.getX() - kInsetX) / (plot.getWidth() - 2.0f * kInsetX) * 200.0f - 100.0f;
}

float StageDisplay::yForLevel (float db) const
{
    return plot.getY() + (kTopDb - db) / (kTopDb - kBottomDb) * plot.getHeight();
}

float StageDisplay::levelForY (float y) const
{
    return kTopDb - (y - plot.getY()) / plot.getHeight() * (kTopDb - kBottomDb);
}

Point<float> StageDisplay::voicePosition (int voice) const
{
    const auto ids = voiceIds (voice);
    return { xForPan (parameter (ids.pan)), yForLevel (parameter (ids.level)) };
}

int StageDisplay::voiceAt (Point<float> position) const
{
    int best = -1;
    auto nearest = 20.0f;

    for (int i = 0; i < dbx::kNumVoices; ++i)
    {
        // A selected voice wins a tie, so that it can be pulled out from
        // under another one.
        const auto distance = voicePosition (i).getDistanceFrom (position) - (isSelected (i) ? 3.0f : 0.0f);

        if (distance < nearest)
        {
            nearest = distance;
            best = i;
        }
    }

    return best;
}

float StageDisplay::parameter (const String& id) const
{
    return processor.apvts.getRawParameterValue (id)->load();
}

void StageDisplay::setParameter (const String& id, float value)
{
    if (auto* p = processor.apvts.getParameter (id))
        p->setValueNotifyingHost (p->convertTo0to1 (p->getNormalisableRange().snapToLegalValue (value)));
}

void StageDisplay::gesture (const String& id, bool begin)
{
    if (auto* p = processor.apvts.getParameter (id))
    {
        if (begin)
            p->beginChangeGesture();
        else
            p->endChangeGesture();
    }
}

void StageDisplay::changeParameter (const String& id, float value)
{
    gesture (id, true);
    setParameter (id, value);
    gesture (id, false);
}

//==============================================================================
void StageDisplay::mouseMove (const MouseEvent& e)
{
    const auto over = voiceAt (e.position);

    if (over != hovered)
    {
        hovered = over;
        setMouseCursor (over >= 0 ? MouseCursor::DraggingHandCursor : MouseCursor::NormalCursor);
        repaint();
    }
}

void StageDisplay::mouseExit (const MouseEvent&)
{
    hovered = -1;
    repaint();
}

void StageDisplay::mouseDown (const MouseEvent& e)
{
    const auto voice = voiceAt (e.position);

    // A right click puts a voice back where it started, and the rest of the
    // selection with it.
    if (e.mods.isPopupMenu())
    {
        if (voice < 0)
            return;

        for (const auto i : withSelection (voice))
        {
            const auto ids = voiceIds (i);

            for (const auto& id : { ids.pan, ids.level, ids.delay, ids.detune })
                if (auto* p = processor.apvts.getParameter (id))
                    changeParameter (id, p->convertFrom0to1 (p->getDefaultValue()));
        }

        return;
    }

    const auto adding = e.mods.isCtrlDown() || e.mods.isShiftDown() || e.mods.isCommandDown();
    dragOrigin = e.position;

    // In the empty: the start of a frame, which adds to the selection with
    // Ctrl or Shift held and replaces it without.
    if (voice < 0)
    {
        if (! plot.contains (e.position))
            return;

        framing = true;

        if (! adding)
            inSelection.fill (false);

        frameBase = inSelection;
        frame = { e.position, e.position };
        selectionChanged();
        return;
    }

    if (adding)
    {
        inSelection[(size_t) voice] = ! inSelection[(size_t) voice];

        if (inSelection[(size_t) voice])
            selected = voice;

        selectionChanged();

        if (! inSelection[(size_t) voice])
            return;
    }
    else if (! inSelection[(size_t) voice])
    {
        // A click on a voice that is not selected selects it alone; on one
        // that is, the selection stays, to be dragged as a whole.
        select (voice);
    }
    else
    {
        selected = voice;
        selectionChanged();
    }

    dragging = voice;

    for (const auto i : withSelection (voice))
    {
        const auto ids = voiceIds (i);

        dragStart[(size_t) i] = { parameter (ids.pan), parameter (ids.level) };
        gesture (ids.pan, true);
        gesture (ids.level, true);
    }
}

void StageDisplay::mouseDrag (const MouseEvent& e)
{
    if (framing)
    {
        frame = { dragOrigin, e.position };

        for (int i = 0; i < dbx::kNumVoices; ++i)
            inSelection[(size_t) i] = frameBase[(size_t) i] || frame.contains (voicePosition (i));

        selectionChanged();
        return;
    }

    if (dragging < 0)
        return;

    const auto across = panForX (e.position.x) - panForX (dragOrigin.x);
    const auto lift = levelForY (e.position.y) - levelForY (dragOrigin.y);

    for (const auto i : withSelection (dragging))
    {
        const auto ids = voiceIds (i);

        setParameter (ids.pan, dragStart[(size_t) i].pan + across);
        setParameter (ids.level, dragStart[(size_t) i].level + lift);
    }

    repaint();
}

void StageDisplay::mouseUp (const MouseEvent&)
{
    if (framing)
    {
        framing = false;
        selectionChanged();
        return;
    }

    if (dragging < 0)
        return;

    for (const auto i : withSelection (dragging))
    {
        gesture (voiceIds (i).pan, false);
        gesture (voiceIds (i).level, false);
    }

    dragging = -1;
}

void StageDisplay::mouseDoubleClick (const MouseEvent& e)
{
    if (e.mods.isPopupMenu())
        return;

    const auto voice = voiceAt (e.position);

    if (voice < 0)
        return;

    // Switch it off, or bring it back, and the rest of the selection with it.
    const auto on = parameter (voiceIds (voice).on) > 0.5f ? 0.0f : 1.0f;

    for (const auto i : withSelection (voice))
        changeParameter (voiceIds (i).on, on);
}

void StageDisplay::mouseWheelMove (const MouseEvent& e, const MouseWheelDetails& wheel)
{
    auto voice = voiceAt (e.position);

    if (voice < 0 && plot.contains (e.position))
        voice = selected;

    if (voice < 0 || wheel.deltaY == 0.0f)
        return;

    // A cent a notch; a tenth with Shift held.
    const auto step = (e.mods.isShiftDown() ? 0.1f : 1.0f) * (wheel.deltaY > 0.0f ? 1.0f : -1.0f);

    for (const auto i : withSelection (voice))
    {
        const auto id = voiceIds (i).detune;
        changeParameter (id, parameter (id) + step);
    }
}

//==============================================================================
void StageDisplay::paintGrid (Graphics& g)
{
    // Left and right along the foot, the level down the side.
    const std::pair<float, const char*> places[] = { { -100.0f, "L" }, { -50.0f, "50" }, { 0.0f, "C" }, { 50.0f, "50" }, { 100.0f, "R" } };

    for (const auto& [pan, name] : places)
    {
        sobre::vline (g, xForPan (pan), plot.getY(), plot.getBottom(), sobre::grid);
        sobre::write (g, name, xForPan (pan), plot.getBottom() + 19.0f + kPointRadius * 0.5f, sobre::mono (12.0f), sobre::dim);
    }

    for (auto db = kTopDb; db >= kBottomDb; db -= 6.0f)
    {
        sobre::hline (g, plot.getX(), plot.getRight(), yForLevel (db), db == 0.0f ? sobre::axis : sobre::grid);
        sobre::write (g, (db > 0.0f ? "+" : "") + String (roundToInt (db)), plot.getX() - 10.0f, yForLevel (db) + 4.0f, sobre::mono (11.5f),
                      sobre::dim, Justification::right);
    }
}

void StageDisplay::paintVoices (Graphics& g)
{
    const auto pitch = parameter ("pitch");
    const auto formant = parameter ("formant");
    const auto floor = plot.getBottom();
    const auto manipulating = parameter ("harm") != 0.0f || parameter ("fm") != 0.0f
                              || parameter ("alt") != 0.0f || parameter ("smear") != 0.0f
                              || parameter ("ratio") != 100.0f || parameter ("octave") != 0.0f
                              || parameter ("glide") != 0.0f || parameter ("stereo") != 0.0f
                              || parameter ("spread") != 0.0f;

    // The stems first, then the points over all of them, and the voice in
    // the panel last.
    for (int i = 0; i < dbx::kNumVoices; ++i)
    {
        const auto on = parameter (voiceIds (i).on) > 0.5f;
        const auto centre = voicePosition (i);
        const auto height = jmax (0.0f, floor - centre.y - kPointRadius);

        // How loud it is set: a stem from the floor of the stage.
        g.setColour (voiceColour (i).withAlpha (! on ? 0.15f : isSelected (i) ? 0.5f : 0.28f));
        g.fillRect (centre.x - 1.0f, floor - height, 2.0f, height);

        // How loud it is at this moment: the stem filling up.
        if (on)
        {
            const auto db = Decibels::gainToDecibels (shownLevel[(size_t) i], -60.0f);
            const auto reach = height * jlimit (0.0f, 1.0f, (db + 54.0f) / 54.0f);

            g.setColour (voiceColour (i));
            g.fillRoundedRectangle (centre.x - 2.0f, floor - reach, 4.0f, reach, 2.0f);
        }
    }

    for (int order = 0; order < dbx::kNumVoices; ++order)
    {
        const auto i = order < dbx::kNumVoices - 1 ? (order >= selected ? order + 1 : order) : selected;
        const auto ids = voiceIds (i);
        const auto on = parameter (ids.on) > 0.5f;
        const auto centre = voicePosition (i);
        const auto colour = voiceColour (i);
        const auto shape = Rectangle<float> (2.0f * kPointRadius, 2.0f * kPointRadius).withCentre (centre);

        if (isSelected (i) || i == hovered)
        {
            g.setColour (colour.withAlpha (isSelected (i) ? 0.7f : 0.35f));
            g.drawEllipse (shape.expanded (7.0f), 1.5f);
        }

        // Switched off, the ring stays where it was, empty.
        g.setColour (on ? colour : sobre::ground);
        g.fillEllipse (shape);

        if (! on)
        {
            g.setColour (colour.withAlpha (0.6f));
            g.drawEllipse (shape.reduced (0.8f), 1.6f);
        }

        sobre::write (g, voiceTag (i), centre.x, centre.y + 4.2f, sobre::text (i == 0 || i == dbx::kNumVoices - 1 ? 11.0f : 12.5f),
                      on ? Colour (0xff111111) : colour.withAlpha (0.7f));

        // A voice that is being manipulated wears a mark over its shoulder.
        if (manipulating && parameter (ids.manip) > 0.5f)
        {
            const Point<float> c { centre.x + kPointRadius + 1.0f, centre.y - kPointRadius - 1.0f };
            Path mark;
            mark.addQuadrilateral (c.x, c.y - 4.5f, c.x + 4.5f, c.y, c.x, c.y + 4.5f, c.x - 4.5f, c.y);
            g.setColour (sobre::accent().withAlpha (on ? 1.0f : 0.5f));
            g.fillPath (mark);
        }

        // Beside it what the stage does not show: how late, how far out of
        // tune, then the pitch and the formant when they are for it.
        const auto& state = processor.apvts;
        StringArray lines { state.getParameter (ids.delay)->getCurrentValueAsText(), state.getParameter (ids.detune)->getCurrentValueAsText() };

        if (parameter (ids.shift) > 0.5f)
        {
            if (std::abs (pitch) > 0.005f)
                lines.add ("P " + signedText (pitch));

            if (std::abs (formant) > 0.005f)
                lines.add ("F " + signedText (formant));
        }

        auto y = jmin (centre.y - 1.0f, floor - 6.0f - 17.0f * (float) (lines.size() - 1));

        for (int n = 0; n < lines.size(); ++n, y += 17.0f)
        {
            const auto shade = (n == 0 ? sobre::ink : n == 1 ? sobre::dim : sobre::data()).withMultipliedAlpha (on ? 1.0f : 0.5f);
            const auto x = centre.x + kPointRadius + 14.0f;

            // Kept clear of whatever passes behind.
            GlyphArrangement glyphs;
            glyphs.addLineOfText (sobre::mono (12.5f), lines[n], x, y);
            Path outline;
            glyphs.createPath (outline);
            g.setColour (sobre::ground);
            g.strokePath (outline, PathStrokeType (5.0f, PathStrokeType::curved, PathStrokeType::rounded));
            sobre::write (g, lines[n], x, y, sobre::mono (12.5f), shade, Justification::left);
        }
    }
}

void StageDisplay::paint (Graphics& g)
{
    paintGrid (g);
    paintVoices (g);

    if (framing)
    {
        g.setColour (sobre::accent().withAlpha (0.12f));
        g.fillRect (frame);
        g.setColour (sobre::accent());
        g.drawRect (frame, 1.0f);
    }

    // The gestures, under the stage.
    sobre::write (g, "Drag to move     Wheel to detune     Double-click to mute     Right-click to reset     Shift-click for several",
                  plot.getCentreX(), plot.getBottom() + 50.0f, sobre::text (12.5f), sobre::dim);

    // The rule between the stage and the panel under it.
    sobre::hline (g, 8.0f, (float) getWidth() - 6.0f, (float) (getHeight() - kPanelHeight) + 6.0f);
}

} // namespace onirique
