#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace rack
{
inline const juce::Colour ink{0xffe4e0d5}, muted{0xffb7b4a8}, amber{0xffffbd6d},
    green{0xff98d8aa}, red{0xffff8380}, blue{0xff9bbdff}, violet{0xffc9b2ed},
    edge{0xff484c4e}, panel{0xff25292b}, well{0xff171a1a};
inline constexpr auto accentId = juce::TextButton::buttonOnColourId;
inline constexpr int activityColourId = 0x2300001;

inline juce::Font labelFont(float height = 12.0f)
{
    return juce::Font(juce::FontOptions(height, juce::Font::bold).withKerningFactor(0.07f));
}

class LookAndFeel final : public juce::LookAndFeel_V4
{
public:
    LookAndFeel()
    {
        setColour(juce::TextButton::buttonOnColourId, amber);
        setColour(activityColourId, juce::Colours::transparentBlack);
        setColour(juce::TextButton::textColourOffId, ink);
        setColour(juce::Label::textColourId, muted);
        setColour(juce::ComboBox::backgroundColourId, well);
        setColour(juce::ComboBox::outlineColourId, edge);
        setColour(juce::ComboBox::textColourId, ink);
        setColour(juce::ComboBox::arrowColourId, amber);
        setColour(juce::PopupMenu::backgroundColourId, panel);
        setColour(juce::PopupMenu::textColourId, ink);
        setColour(juce::PopupMenu::highlightedBackgroundColourId, amber);
        setColour(juce::PopupMenu::highlightedTextColourId, well);
        setColour(juce::Slider::textBoxBackgroundColourId, well);
        setColour(juce::Slider::textBoxOutlineColourId, edge);
        setColour(juce::Slider::textBoxTextColourId, ink);
        setColour(juce::ToggleButton::textColourId, ink);
        setColour(juce::ToggleButton::tickColourId, amber);
        setColour(juce::ToggleButton::tickDisabledColourId, edge);
    }

    void drawButtonBackground(juce::Graphics& g, juce::Button& button,
                              const juce::Colour&, bool hovered, bool down) override
    {
        auto bounds = button.getLocalBounds().toFloat().reduced(1.0f);
        const bool enabled = button.isEnabled();
        const bool lit = button.getToggleState();
        const auto accent = button.findColour(accentId);
        const auto activity = button.findColour(activityColourId);
        const auto top = down ? juce::Colour(0xff26292b)
            : hovered && enabled ? juce::Colour(0xff4a4e50) : juce::Colour(0xff383c3e);

        g.setColour(juce::Colour(0xff101213));
        g.fillRoundedRectangle(bounds, 5.0f);
        auto face = bounds.reduced(1.5f).withTrimmedBottom(down ? 0.0f : 3.0f);
        g.setGradientFill(juce::ColourGradient(top, face.getTopLeft(),
            juce::Colour(0xff242729), face.getBottomLeft(), false));
        g.fillRoundedRectangle(face, 4.0f);
        g.setColour(lit ? accent.withAlpha(0.65f) : edge);
        g.drawRoundedRectangle(face, 4.0f, 1.0f);
        if (lit || button.getHeight() >= 54)
        {
            const auto lamp = juce::Rectangle<float>(26.0f, 3.0f)
                .withCentre({face.getCentreX(), face.getY() + 7.0f});
            g.setColour(!activity.isTransparent() ? activity : lit ? accent : juce::Colour(0xff151918));
            g.fillRoundedRectangle(lamp, 1.5f);
        }
        if (enabled && button.hasKeyboardFocus(true))
        {
            g.setColour(accent);
            g.drawRoundedRectangle(bounds.reduced(0.5f), 5.0f, 1.0f);
        }
    }

    void drawButtonText(juce::Graphics& g, juce::TextButton& button, bool, bool down) override
    {
        const auto lines = juce::StringArray::fromLines(button.getButtonText());
        const bool tall = button.getHeight() >= 54;
        const auto colour = button.getToggleState() ? button.findColour(accentId) : ink;
        g.setColour(colour.withMultipliedAlpha(button.isEnabled() || button.getToggleState() ? 1.0f : 0.56f));
        auto text = button.getLocalBounds().reduced(6, 4).translated(0, down ? 1 : 0);
        if (lines.size() > 1)
        {
            text.removeFromTop(9);
            g.setFont(labelFont(24.0f));
            g.drawFittedText(lines[0], text.removeFromTop(28), juce::Justification::centred, 1);
            g.setFont(labelFont(11.0f));
            g.drawFittedText(lines[1], text, juce::Justification::centred, 1);
            return;
        }
        if (tall)
            text.removeFromTop(6);
        g.setFont(labelFont(tall ? 17.0f : 12.5f));
        g.drawFittedText(button.getButtonText(), text, juce::Justification::centred, 1);
    }

    void drawLinearSlider(juce::Graphics& g, int x, int y, int width, int height, float sliderPos,
                          float minPos, float maxPos, juce::Slider::SliderStyle style,
                          juce::Slider& slider) override
    {
        if (style != juce::Slider::LinearHorizontal)
        {
            juce::LookAndFeel_V4::drawLinearSlider(g, x, y, width, height, sliderPos,
                                                  minPos, maxPos, style, slider);
            return;
        }

        constexpr float thumbWidth = 19.0f;
        const auto centre = y + height / 2.0f;
        const auto left = x + thumbWidth / 2.0f;
        const auto span = width - thumbWidth;
        const auto accent = slider.findColour(juce::Slider::trackColourId)
            .withMultipliedAlpha(slider.isEnabled() ? 1.0f : 0.45f);
        g.setColour(edge);
        for (int mark = 0; mark <= 10; ++mark)
        {
            const auto tick = left + span * static_cast<float>(mark) / 10.0f;
            g.drawVerticalLine(juce::roundToInt(tick), centre + 5.0f,
                               centre + (mark % 5 == 0 ? 10.0f : 8.0f));
        }
        g.setColour(well);
        g.fillRoundedRectangle({left, centre - 2.5f, span, 5.0f}, 2.5f);
        g.setColour(accent.withMultipliedAlpha(0.65f));
        g.fillRoundedRectangle({left, centre - 1.5f, juce::jmax(0.0f, sliderPos - left), 3.0f}, 1.5f);
        const auto thumb = juce::Rectangle<float>(thumbWidth, 15.0f).withCentre({sliderPos, centre});
        g.setColour(juce::Colour(0xff555a59));
        g.fillRoundedRectangle(thumb, 3.0f);
        g.setColour(accent);
        g.drawVerticalLine(juce::roundToInt(sliderPos), thumb.getY() + 3.0f, thumb.getBottom() - 3.0f);
        if (slider.isEnabled() && slider.hasKeyboardFocus(true))
            g.drawRoundedRectangle(thumb.expanded(1.0f), 3.0f, 1.0f);
    }
};
}
