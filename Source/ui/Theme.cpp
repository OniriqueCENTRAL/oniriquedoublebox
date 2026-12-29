#include "Theme.h"
#include "OniriqueKnob.h"

namespace onirique::theme
{

using namespace juce;

OniriqueLookAndFeel::OniriqueLookAndFeel()
{
    onirique::look::load();   // la couleur de l'interface choisie (avant de copier les couleurs)
    applyColours();
}

// les couleurs des menus, champs et boutons : recopiées ici, et de nouveau quand la couleur de l'interface change
void OniriqueLookAndFeel::applyColours()
{
    setColour (ResizableWindow::backgroundColourId, night);
    setColour (Label::textColourId, mist);
    setColour (ComboBox::backgroundColourId, Colour (0x59000000));
    setColour (ComboBox::textColourId, mist);
    setColour (ComboBox::outlineColourId, line);
    setColour (ComboBox::arrowColourId, ember);
    // Just short of opaque: that is what makes the menu's window one that can
    // have rounded corners.
    setColour (PopupMenu::backgroundColourId, deep2.withAlpha (0.99f));
    setColour (PopupMenu::textColourId, mist);
    setColour (PopupMenu::highlightedBackgroundColourId, ember);
    setColour (PopupMenu::highlightedTextColourId, Colours::white);
    setColour (TextButton::buttonColourId, Colour (0x4d000000));
    setColour (TextButton::buttonOnColourId, ember);
    setColour (TextButton::textColourOffId, haze);
    setColour (TextButton::textColourOnId, Colours::white);
    // A readout being typed into.
    setColour (TextEditor::backgroundColourId, Colour (0xff120607));
    setColour (TextEditor::textColourId, Colours::white);
    setColour (TextEditor::highlightColourId, ember.withAlpha (0.55f));
    setColour (TextEditor::highlightedTextColourId, Colours::white);
    setColour (TextEditor::outlineColourId, Colours::transparentBlack);
    setColour (TextEditor::focusedOutlineColourId, Colours::transparentBlack);
    setColour (CaretComponent::caretColourId, emberLit);
}

void OniriqueLookAndFeel::drawRotarySlider (Graphics& g, int x, int y, int width, int height,
                                            float sliderPos, float startAngle, float endAngle,
                                            Slider& slider)
{
    const auto& properties = slider.getProperties();
    const auto accent = properties.contains ("accent") ? Colour ((uint32) (int64) properties["accent"]) : sobre::accent();

    // The ticks light up from where the control does nothing: the start of its
    // course, or zero when it goes both ways.
    const auto origin = properties.contains ("bipolar") ? 0.5f
                      : ! properties.contains ("unipolar") && slider.getMinimum() < 0.0 && slider.getMaximum() > 0.0
                            ? (float) slider.valueToProportionOfLength (0.0) : 0.0f;
    const auto area = Rectangle<int> (x, y, width, height).toFloat();

    sobre::knob (g, area.getCentre(), jmin (area.getWidth(), area.getHeight()) / 3.0f, sliderPos, startAngle, endAngle, accent, origin,
                 slider.isMouseOverOrDragging(), (int) properties.getWithDefault ("ticks", 25));
}
void OniriqueLookAndFeel::drawButtonBackground (Graphics& g, Button& button, const Colour&,
                                                bool highlighted, bool down)
{
    const auto r = button.getLocalBounds().toFloat();

    // A head of the tape: filled when it reads.
    if (button.getProperties().contains ("head"))
    {
        g.setColour (button.getToggleState() ? sobre::data() : onirique::look::tint (0xff2a1115));
        g.fillRoundedRectangle (r, 5.0f);
        g.setColour (button.getToggleState() ? sobre::data() : onirique::look::tint (0xff8c2938));
        g.drawRoundedRectangle (r.reduced (0.5f), 5.0f, 1.0f);
        return;
    }

    if (button.getToggleState())
        sobre::litBox (g, r);
    else
        sobre::box (g, r, highlighted || down);
}

void OniriqueLookAndFeel::drawButtonText (Graphics& g, TextButton& button, bool, bool)
{
    const auto on = button.getToggleState();
    g.setColour (on && button.getProperties().contains ("head") ? sobre::ground : on ? Colours::white : ! button.isEnabled() ? sobre::low : button.isOver() ? sobre::ink : sobre::dim);
    g.setFont (sobre::text ((float) button.getProperties().getWithDefault ("px", 12.0f)));
    g.drawText (button.getButtonText(), button.getLocalBounds(), Justification::centred, false);
}

void OniriqueLookAndFeel::drawComboBox (Graphics& g, int width, int height, bool,
                                        int, int, int, int, ComboBox& box)
{
    const auto bounds = Rectangle<float> (0.0f, 0.0f, (float) width, (float) height);
    sobre::box (g, bounds, box.isMouseOver());
    sobre::chevron (g, { bounds.getRight() - 16.0f, bounds.getCentreY() });
}

void OniriqueLookAndFeel::positionComboBoxText (ComboBox& box, Label& label)
{
    label.setBounds (8, 0, box.getWidth() - 32, box.getHeight());
    label.setFont (sobre::text (12.0f));
}

//==============================================================================
void OniriqueLookAndFeel::drawPopupMenuBackgroundWithOptions (Graphics& g, int width, int height,
                                                              const PopupMenu::Options&)
{
    const auto bounds = Rectangle<float> (0.0f, 0.0f, (float) width, (float) height);
    g.setColour (Colour (0xff121012));
    g.fillRoundedRectangle (bounds, 12.0f);
    g.setColour (Colour (0xff4a4347));
    g.drawRoundedRectangle (bounds.reduced (0.5f), 12.0f, 1.0f);
}

void OniriqueLookAndFeel::drawPopupMenuItemWithOptions (Graphics& g, const Rectangle<int>& area, bool highlighted,
                                                        const PopupMenu::Item& item, const PopupMenu::Options&)
{
    if (item.isSeparator)
    {
        g.setColour (sobre::rule);
        g.fillRect (area.reduced (14, 0).withSizeKeepingCentre (area.getWidth() - 28, 1));
        return;
    }

    const auto bounds = area.toFloat();

    if (highlighted && item.isEnabled)
    {
        g.setColour (Colour (0xff231f22));
        g.fillRoundedRectangle (bounds.reduced (6.0f, 1.0f), 7.0f);
    }

    if (item.isTicked)
    {
        g.setColour (sobre::accent());
        g.fillEllipse (Rectangle<float> (7.0f, 7.0f).withCentre ({ bounds.getX() + 20.0f, bounds.getCentreY() }));
    }

    g.setColour ((item.isTicked ? Colours::white : mist.withAlpha (0.88f)).withMultipliedAlpha (item.isEnabled ? 1.0f : 0.35f));
    g.setFont (displayFont (13.5f, item.isTicked));
    g.drawText (item.text, bounds.withTrimmedLeft (36.0f).withTrimmedRight (12.0f),
                Justification::centredLeft, true);
}

void OniriqueLookAndFeel::drawPopupMenuSectionHeaderWithOptions (Graphics& g, const Rectangle<int>& area,
                                                                 const String& name, const PopupMenu::Options&)
{
    const auto font = sobre::text (12.0f);
    const auto textWidth = GlyphArrangement::getStringWidth (font, name);
    const auto bounds = area.toFloat().withTrimmedLeft (22.0f).withTrimmedRight (22.0f);

    g.setColour (haze);
    g.setFont (font);
    g.drawText (name, bounds, Justification::centredLeft, false);

    // The rule that runs from the heading to the edge of the card.
    g.setColour (sobre::rule);
    g.fillRect (bounds.withTrimmedLeft (textWidth + 12.0f).withSizeKeepingCentre (
                    jmax (0.0f, bounds.getWidth() - textWidth - 12.0f), 1.0f)
                    .withX (bounds.getX() + textWidth + 12.0f));
}

void OniriqueLookAndFeel::getIdealPopupMenuItemSizeWithOptions (const String& text, bool isSeparator, int,
                                                                int& idealWidth, int& idealHeight,
                                                                const PopupMenu::Options&)
{
    if (isSeparator)
    {
        idealWidth = 60;
        idealHeight = 13;
        return;
    }

    idealWidth = roundToInt (GlyphArrangement::getStringWidth (displayFont (13.5f), text)) + 56;
    idealHeight = 30;
}

int OniriqueLookAndFeel::getPopupMenuBorderSizeWithOptions (const PopupMenu::Options&)
{
    return 10;
}

int OniriqueLookAndFeel::getMenuWindowFlags()
{
    // No system shadow: it is square, and the card is not.
    return 0;
}

//==============================================================================
namespace
{
    constexpr int kTooltipWidth = 250;

    TextLayout layoutTooltip (const String& text)
    {
        AttributedString s;
        s.setJustification (Justification::centredLeft);
        s.append (text, displayFont (12.5f, false), mist);

        TextLayout layout;
        layout.createLayout (s, (float) kTooltipWidth);
        return layout;
    }
}

Rectangle<int> OniriqueLookAndFeel::getTooltipBounds (const String& text, Point<int> screenPos,
                                                      Rectangle<int> parentArea)
{
    const auto layout = layoutTooltip (text);
    const auto width = roundToInt (layout.getWidth()) + 22;
    const auto height = roundToInt (layout.getHeight()) + 14;

    // Below and to the right of the pointer, or on the other side when that
    // would run off the edge.
    return Rectangle<int> (screenPos.x > parentArea.getCentreX() ? screenPos.x - width - 12 : screenPos.x + 18,
                           screenPos.y > parentArea.getCentreY() ? screenPos.y - height - 10 : screenPos.y + 18,
                           width, height)
               .constrainedWithin (parentArea);
}

void OniriqueLookAndFeel::drawTooltip (Graphics& g, const String& text, int width, int height)
{
    const auto bounds = Rectangle<float> (0.0f, 0.0f, (float) width, (float) height);

    g.setColour (Colour (0xff1b181b));
    g.fillRoundedRectangle (bounds, 8.0f);
    g.setColour (Colour (0xff4a4347));
    g.drawRoundedRectangle (bounds.reduced (0.5f), 8.0f, 1.0f);

    layoutTooltip (text).draw (g, bounds.reduced (11.0f, 7.0f));
}

Font OniriqueLookAndFeel::getLabelFont (Label& label)
{
    if (label.getProperties().contains ("box"))
        return capsFont (10.5f);

    return label.getProperties().contains ("pill") ? sobre::mono ((float) label.getProperties().getWithDefault ("px", 12.5f)) : sobre::text (12.0f);
}

void OniriqueLookAndFeel::drawLabel (Graphics& g, Label& label)
{
    // A label standing in for a drop-down while its text is typed: the same
    // capsule, opaque so that what it covers does not show, and lit.
    if (label.getProperties().contains ("box"))
    {
        const auto box = label.getLocalBounds().toFloat().reduced (0.5f);
        const auto corner = box.getHeight() * 0.5f;

        g.setColour (onirique::look::tint (0xff1c070b));
        g.fillRoundedRectangle (box, corner);
        g.setColour (ember.withAlpha (0.2f));
        g.drawRoundedRectangle (box.expanded (1.5f), corner + 1.5f, 3.0f);
        g.setColour (emberLit);
        g.drawRoundedRectangle (box, corner, 1.3f);

        if (! label.isBeingEdited())
        {
            g.setColour (mist);
            g.setFont (getLabelFont (label));
            g.drawText (label.getText(), label.getBorderSize().subtractedFrom (label.getLocalBounds()),
                        Justification::centredLeft, true);
        }

        return;
    }

    if (! label.getProperties().contains ("pill"))
    {
        LookAndFeel_V4::drawLabel (g, label);
        return;
    }

    if (label.isBeingEdited())
        return;

    // A value under its dial: plain figures, with no box around them.
    g.setColour (sobre::ink.withMultipliedAlpha (label.isEnabled() ? 1.0f : 0.4f));
    g.setFont (getLabelFont (label));
    g.drawText (label.getText(), label.getLocalBounds(), Justification::centred, false);
}

} // namespace onirique::theme
