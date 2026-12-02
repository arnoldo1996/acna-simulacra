#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "AcnaBrandTheme.h"

namespace simulacra::theme
{

inline  juce::Colour background    { 0xff0b0b0c };
inline  juce::Colour backgroundLow { 0xff070709 };
inline  juce::Colour panel         { 0xff141416 };
inline  juce::Colour panelDeep     { 0xff101012 };
inline  juce::Colour panelTop      { 0xff18181b };
inline  juce::Colour edge          { 0xff26262b };
inline  juce::Colour edgeBright    { 0xff3c3c44 };
inline  juce::Colour text          { 0xffe9e6e0 };
inline  juce::Colour muted         { 0xff8c8c95 };
inline  juce::Colour faint         { 0xff56565e };
inline const juce::Colour accent        { 0xffe0662e };
inline const juce::Colour accentSoft    { 0xffb9521f };
inline const juce::Colour green         { 0xff57b894 };
inline const juce::Colour amber         { 0xffd9a441 };

inline juce::Font mono (float height, bool bold = false)
{
    return juce::Font (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(),
                                          height, bold ? juce::Font::bold : juce::Font::plain));
}

inline juce::Font sans (float height, bool bold = false)
{
    return juce::Font (juce::FontOptions ("Segoe UI", height,
                                          bold ? juce::Font::bold : juce::Font::plain));
}

inline void drawPanel (juce::Graphics& g, juce::Rectangle<float> bounds,
                       juce::Colour accentColour, const juce::String& title,
                       const juce::String& index = {})
{
    juce::ColourGradient gradient (panelTop, bounds.getX(), bounds.getY(),
                                   panelDeep, bounds.getX(), bounds.getBottom(), false);
    g.setGradientFill (gradient);
    g.fillRoundedRectangle (bounds, 8.0f);

    g.setColour (edge);
    g.drawRoundedRectangle (bounds.reduced (0.5f), 8.0f, 1.0f);

    g.setColour (accentColour.withAlpha (0.85f));
    g.fillRoundedRectangle (bounds.getX() + 1.0f, bounds.getY() + 1.0f,
                            bounds.getWidth() - 2.0f, 2.0f, 1.0f);

    auto header = bounds.reduced (12.0f, 8.0f).removeFromTop (16.0f);

    if (index.isNotEmpty())
    {
        g.setFont (mono (9.0f, true));
        g.setColour (accentColour);
        g.drawText (index, header.removeFromLeft (24.0f), juce::Justification::centredLeft);
    }

    g.setFont (mono (9.5f, true));
    g.setColour (text.withAlpha (0.9f));
    g.drawText (title.toUpperCase(), header, juce::Justification::centredLeft);
}

inline void drawBackground (juce::Graphics& g, juce::Rectangle<float> bounds)
{
    juce::ColourGradient gradient (background, bounds.getX(), bounds.getY(),
                                   backgroundLow, bounds.getX(), bounds.getBottom(), false);
    g.setGradientFill (gradient);
    g.fillAll();

    g.setColour (juce::Colour (0xff1a1a1d).withAlpha (0.35f));

    for (float x = 0.0f; x < bounds.getWidth(); x += 32.0f)
        g.drawVerticalLine ((int) x, 0.0f, bounds.getHeight());

    for (float y = 0.0f; y < bounds.getHeight(); y += 32.0f)
        g.drawHorizontalLine ((int) y, 0.0f, bounds.getWidth());
}

inline void drawLogo (juce::Graphics& g, juce::Rectangle<float> bounds, juce::Colour colour)
{
    const auto centreX = bounds.getCentreX();

    juce::Path outer;
    outer.startNewSubPath (centreX, bounds.getY());
    outer.lineTo (bounds.getRight(), bounds.getBottom());
    outer.lineTo (bounds.getX() + bounds.getWidth() * 0.62f, bounds.getBottom());
    outer.lineTo (centreX, bounds.getY() + bounds.getHeight() * 0.52f);
    outer.lineTo (bounds.getX() + bounds.getWidth() * 0.38f, bounds.getBottom());
    outer.lineTo (bounds.getX(), bounds.getBottom());
    outer.closeSubPath();

    g.setColour (colour);
    g.fillPath (outer);

    juce::Path core;
    core.addTriangle (centreX, bounds.getY() + bounds.getHeight() * 0.18f,
                      centreX + bounds.getWidth() * 0.16f, bounds.getBottom() - bounds.getHeight() * 0.18f,
                      centreX - bounds.getWidth() * 0.16f, bounds.getBottom() - bounds.getHeight() * 0.18f);

    g.setColour (theme::background);
    g.fillPath (core);
}

inline void drawGrip (juce::Graphics& g, juce::Rectangle<float> area)
{
    g.setColour (faint.withAlpha (0.7f));

    for (int row = 0; row < 3; ++row)
    {
        const float y = area.getY() + 2.0f + (float) row * 4.0f;

        for (int column = 0; column < 3; ++column)
            g.fillEllipse (area.getX() + (float) column * 4.0f, y, 1.6f, 1.6f);
    }
}


inline void refreshBrandPalette()
{
    const auto& p = acna::brandtheme::palette();
    background = p.background;
    backgroundLow = p.backgroundAlt;
    panel = p.surface;
    panelDeep = p.backgroundAlt;
    panelTop = p.surfaceAlt;
    edge = p.border;
    edgeBright = p.borderStrong;
    text = p.text;
    muted = p.textMuted;
    faint = p.textFaint;
}

inline struct BrandThemeInit
{
    BrandThemeInit()
    {
        acna::brandtheme::initProduct (acna::brandtheme::Product::Simulacra);
        refreshBrandPalette();
        acna::brandtheme::addListener ([] { refreshBrandPalette(); });
    }
} brandThemeInit;
} // namespace simulacra::theme

