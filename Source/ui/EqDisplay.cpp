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
#include "EqDisplay.h"

#include "OniriqueSobre.h"
#include "Theme.h"

namespace onirique
{

using namespace theme;

namespace
{
    constexpr float kMinHz = 20.0f;
    constexpr float kMaxHz = 20000.0f;
    constexpr float kSpan = 15.0f;      // dB from the middle line to either edge
    constexpr float kPointRadius = 6.5f;
}

const EqDisplay::Band& EqDisplay::band (int index)
{
    static const Band bands[2] = { { "lo_freq", "lo_gain", "Low", Colour (0xffffb454) },
                                   { "hi_freq", "hi_gain", "High", Colour (0xff58d5e3) } };
    return bands[jlimit (0, 1, index)];
}

EqDisplay::EqDisplay (DoubleBoxProcessor& p) : processor (p)
{
    setMouseCursor (MouseCursor::CrosshairCursor);
}

void EqDisplay::resized()
{
    plot = getLocalBounds().toFloat().reduced (10.0f).withTrimmedBottom (16.0f);
}

float EqDisplay::xForHz (float hz) const
{
    return plot.getX() + plot.getWidth() * std::log (hz / kMinHz) / std::log (kMaxHz / kMinHz);
}

float EqDisplay::hzForX (float x) const
{
    return kMinHz * std::pow (kMaxHz / kMinHz, (x - plot.getX()) / plot.getWidth());
}

float EqDisplay::yForDb (float db) const
{
    return plot.getCentreY() - db / kSpan * plot.getHeight() * 0.5f;
}

float EqDisplay::dbForY (float y) const
{
    return (plot.getCentreY() - y) / (plot.getHeight() * 0.5f) * kSpan;
}

float EqDisplay::parameter (const String& id) const
{
    return processor.apvts.getRawParameterValue (id)->load();
}

void EqDisplay::setParameter (const String& id, float value)
{
    if (auto* p = processor.apvts.getParameter (id))
        p->setValueNotifyingHost (p->convertTo0to1 (value));
}

void EqDisplay::gesture (const String& id, bool begin)
{
    if (auto* p = processor.apvts.getParameter (id))
    {
        if (begin)
            p->beginChangeGesture();
        else
            p->endChangeGesture();
    }
}

Point<float> EqDisplay::pointOf (int index) const
{
    // The point stands at the height the shelf reaches, not at the half of
    // it the curve has got to by that frequency.
    return { xForHz (parameter (band (index).freq)), yForDb (parameter (band (index).gain)) };
}

int EqDisplay::bandAt (Point<float> position) const
{
    int best = -1;
    auto nearest = 14.0f;

    for (int i = 0; i < 2; ++i)
    {
        const auto distance = pointOf (i).getDistanceFrom (position);

        if (distance < nearest)
        {
            nearest = distance;
            best = i;
        }
    }

    return best;
}

//==============================================================================
void EqDisplay::mouseMove (const MouseEvent& e)
{
    const auto over = bandAt (e.position);

    if (over != hovered)
    {
        hovered = over;
        repaint();
    }
}

void EqDisplay::mouseExit (const MouseEvent&)
{
    hovered = -1;
    repaint();
}

void EqDisplay::mouseDown (const MouseEvent& e)
{
    dragging = bandAt (e.position);

    if (dragging >= 0)
    {
        gesture (band (dragging).freq, true);
        gesture (band (dragging).gain, true);
    }
}

void EqDisplay::mouseDrag (const MouseEvent& e)
{
    if (dragging < 0)
        return;

    setParameter (band (dragging).freq, hzForX (e.position.x));
    setParameter (band (dragging).gain, dbForY (e.position.y));
    repaint();
}

void EqDisplay::mouseUp (const MouseEvent&)
{
    if (dragging >= 0)
    {
        gesture (band (dragging).freq, false);
        gesture (band (dragging).gain, false);
    }

    dragging = -1;
}

void EqDisplay::mouseDoubleClick (const MouseEvent& e)
{
    const auto index = bandAt (e.position);

    if (index < 0)
        return;

    gesture (band (index).gain, true);
    setParameter (band (index).gain, 0.0f);
    gesture (band (index).gain, false);
    repaint();
}

//==============================================================================
void EqDisplay::paint (Graphics& g)
{
    const auto settings = processor.readSettings();
    const auto rate = processor.getEqSampleRate();
    const auto on = settings.eqOn;

    for (const auto& [hz, name] : std::initializer_list<std::pair<float, const char*>> { { 100.0f, "100" }, { 1000.0f, "1k" }, { 10000.0f, "10k" } })
    {
        sobre::vline (g, xForHz (hz), plot.getY(), plot.getBottom(), sobre::grid);
        sobre::write (g, name, xForHz (hz), plot.getBottom() + 17.0f, sobre::mono (11.0f), sobre::dim);
    }

    sobre::hline (g, plot.getX(), plot.getRight(), yForDb (0.0f), sobre::axis);

    // The curve as it is heard, both shelves together.
    auto drawn = settings;
    drawn.eqOn = true;

    Path curve;
    curve.startNewSubPath (plot.getX(), yForDb (dbx::eqDb (drawn, kMinHz, rate)));

    for (auto x = plot.getX() + 2.0f; x <= plot.getRight(); x += 2.0f)
        curve.lineTo (x, yForDb (dbx::eqDb (drawn, hzForX (x), rate)));

    const auto line = Colours::white.withAlpha (on ? 1.0f : 0.35f);
    g.setColour (line);
    g.strokePath (curve, PathStrokeType (2.0f, PathStrokeType::curved, PathStrokeType::rounded));

    for (int i = 0; i < 2; ++i)
    {
        const auto shape = Rectangle<float> (2.0f * kPointRadius, 2.0f * kPointRadius).withCentre (pointOf (i));

        g.setColour (i == hovered || i == dragging ? sobre::accent() : sobre::ground);
        g.fillEllipse (shape);
        g.setColour (line.withAlpha (1.0f).overlaidWith (sobre::ground.withAlpha (on ? 0.0f : 0.6f)));
        g.drawEllipse (shape, 2.0f);
    }

    // What the point in hand is set to.
    if (const auto shown = dragging >= 0 ? dragging : hovered; shown >= 0)
    {
        const auto& state = processor.apvts;
        sobre::write (g, state.getParameter (band (shown).freq)->getCurrentValueAsText() + "  "
                             + state.getParameter (band (shown).gain)->getCurrentValueAsText(),
                      plot.getCentreX(), plot.getY() + 6.0f, sobre::mono (11.5f), sobre::ink);
    }
}

} // namespace onirique
