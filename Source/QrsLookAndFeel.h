/*
  ==============================================================================

    QrsLookAndFeel.h
    Authentic 1982 German studio rack visual styling & custom components for
    Modenfeld '82 (Quantec Room Simulator inspired reverb).

  ==============================================================================
*/

#pragma once

#include <JuceHeader.h>
#include <array>
#include <cmath>

namespace QrsUi
{

//==============================================================================
// Authentic 1982 German Studio Rack Palette
namespace Palette
{
    inline const juce::Colour chassisTop      (0xFF262A30);
    inline const juce::Colour chassisMid      (0xFF1F2328);
    inline const juce::Colour chassisBot      (0xFF191C21);
    inline const juce::Colour rackEar         (0xFF15181C);
    inline const juce::Colour panelDivider    (0xFF394049);
    inline const juce::Colour sectionBg       (0xFF1A1E23);

    inline const juce::Colour displayBg       (0xFF0A0C0E);
    inline const juce::Colour displayBezel    (0xFF3A414A);

    inline const juce::Colour silkWhite       (0xFFDCE0E6);
    inline const juce::Colour silkMuted       (0xFF8C94A0);
    inline const juce::Colour silkDim         (0xFF5D6570);

    inline const juce::Colour ledRedLit       (0xFFFF2A2A);
    inline const juce::Colour ledRedGlow      (0x55FF1E1E);
    inline const juce::Colour ledRedUnlit     (0xFF251011);

    inline const juce::Colour ledAmberLit     (0xFFFFAE24);
    inline const juce::Colour ledAmberGlow    (0x50FF9E10);
    inline const juce::Colour ledAmberUnlit   (0xFF261D10);

    inline const juce::Colour ledGreenLit     (0xFF34E883);
    inline const juce::Colour ledGreenGlow    (0x4422D870);
    inline const juce::Colour ledGreenUnlit   (0xFF102418);

    inline const juce::Colour knobRedAccent   (0xFFE03A32);
    inline const juce::Colour knobAmberAccent (0xFFE59A28);
    inline const juce::Colour knobSilverAccent(0xFFC8D0D8);
    inline const juce::Colour knobWhiteAccent (0xFFF2F4F7);
}

//==============================================================================
// Custom LookAndFeel for machined 1982 German studio rack knobs & popup menus
class QrsRackLookAndFeel : public juce::LookAndFeel_V4
{
public:
    QrsRackLookAndFeel()
    {
        setColour (juce::PopupMenu::backgroundColourId,            juce::Colour (0xFF16191E));
        setColour (juce::PopupMenu::textColourId,                  Palette::silkWhite);
        setColour (juce::PopupMenu::highlightedBackgroundColourId, juce::Colour (0xFF3A1C1C));
        setColour (juce::PopupMenu::highlightedTextColourId,       Palette::ledRedLit);
        setColour (juce::TooltipWindow::backgroundColourId,        juce::Colour (0xFF121519));
        setColour (juce::TooltipWindow::textColourId,              Palette::silkWhite);
        setColour (juce::TooltipWindow::outlineColourId,           Palette::panelDivider);
    }

    void drawRotarySlider (juce::Graphics& g,
                           int x, int y, int width, int height,
                           float sliderPosProportional,
                           float rotaryStartAngle,
                           float rotaryEndAngle,
                           juce::Slider& slider) override
    {
        const auto bounds = juce::Rectangle<float> (static_cast<float> (x), static_cast<float> (y),
                                                    static_cast<float> (width), static_cast<float> (height));
        const float side = std::min (bounds.getWidth(), bounds.getHeight());
        const float cx = bounds.getCentreX();
        const float cy = bounds.getCentreY();
        const float outerR = side * 0.48f;
        const float knobR  = side * 0.355f;

        const float angle = rotaryStartAngle + sliderPosProportional * (rotaryEndAngle - rotaryStartAngle);
        const auto accentColour = slider.findColour (juce::Slider::thumbColourId);

        // 1. Calibrated silkscreen tick marks around perimeter
        constexpr int numTicks = 11;
        for (int i = 0; i < numTicks; ++i)
        {
            const float norm = static_cast<float> (i) / static_cast<float> (numTicks - 1);
            const float a = rotaryStartAngle + norm * (rotaryEndAngle - rotaryStartAngle) - juce::MathConstants<float>::halfPi;
            const bool isMajor = (i == 0 || i == numTicks - 1 || i == numTicks / 2);

            const float r0 = knobR + 3.2f;
            const float r1 = outerR - (isMajor ? 0.0f : 2.0f);

            const bool isLit = (norm <= sliderPosProportional + 0.01f);
            g.setColour (isLit ? accentColour.withAlpha (isMajor ? 0.90f : 0.65f)
                               : Palette::silkDim.withAlpha (isMajor ? 0.85f : 0.55f));

            g.drawLine (cx + std::cos (a) * r0, cy + std::sin (a) * r0,
                        cx + std::cos (a) * r1, cy + std::sin (a) * r1,
                        isMajor ? 1.5f : 1.0f);
        }

        // 2. Subtle drop shadow under knob body
        g.setColour (juce::Colours::black.withAlpha (0.55f));
        g.fillEllipse (cx - knobR + 1.0f, cy - knobR + 2.5f, knobR * 2.0f, knobR * 2.0f);

        // 3. Machined dark-anodized outer skirt with subtle metallic bevel
        {
            juce::ColourGradient skirtGrad (juce::Colour (0xFF3A3F47), cx - knobR * 0.5f, cy - knobR,
                                            juce::Colour (0xFF14171B), cx + knobR * 0.5f, cy + knobR, false);
            g.setGradientFill (skirtGrad);
            g.fillEllipse (cx - knobR, cy - knobR, knobR * 2.0f, knobR * 2.0f);

            g.setColour (juce::Colour (0xFF0A0C0E));
            g.drawEllipse (cx - knobR, cy - knobR, knobR * 2.0f, knobR * 2.0f, 1.1f);
        }

        // 4. Fine fluted knurling notches around skirt edge
        constexpr int numFlutes = 24;
        g.setColour (juce::Colours::black.withAlpha (0.35f));
        for (int i = 0; i < numFlutes; ++i)
        {
            const float fa = (static_cast<float> (i) / static_cast<float> (numFlutes)) * juce::MathConstants<float>::twoPi;
            g.drawLine (cx + std::cos (fa) * (knobR * 0.83f), cy + std::sin (fa) * (knobR * 0.83f),
                        cx + std::cos (fa) * (knobR * 0.98f), cy + std::sin (fa) * (knobR * 0.98f), 1.0f);
        }

        // 5. Recessed matte anodized inner aluminum cap
        const float capR = knobR * 0.78f;
        {
            juce::ColourGradient capGrad (juce::Colour (0xFF2D3239), cx - capR * 0.4f, cy - capR * 0.8f,
                                          juce::Colour (0xFF1B1E23), cx + capR * 0.4f, cy + capR * 0.8f, false);
            g.setGradientFill (capGrad);
            g.fillEllipse (cx - capR, cy - capR, capR * 2.0f, capR * 2.0f);

            g.setColour (juce::Colour (0xFF474E58).withAlpha (0.55f));
            g.drawEllipse (cx - capR, cy - capR, capR * 2.0f, capR * 2.0f, 0.9f);
        }

        // 6. Crisp German studio indicator line
        const float ptrAngle = angle - juce::MathConstants<float>::halfPi;
        const float p0 = capR * 0.22f;
        const float p1 = knobR * 0.93f;
        const float x0 = cx + std::cos (ptrAngle) * p0;
        const float y0 = cy + std::sin (ptrAngle) * p0;
        const float x1 = cx + std::cos (ptrAngle) * p1;
        const float y1 = cy + std::sin (ptrAngle) * p1;

        g.setColour (accentColour);
        g.drawLine (x0, y0, x1, y1, 2.3f);

        // Bright tip dot
        g.setColour (accentColour.brighter (0.35f));
        g.fillEllipse (x1 - 1.3f, y1 - 1.3f, 2.6f, 2.6f);
    }
};

//==============================================================================
// Authentic Red 7-Segment LED Numeric Display (1982 Quantec QRS / HP style)
class SevenSegmentDisplay : public juce::Component
{
public:
    SevenSegmentDisplay (juce::String titleText, int numDigits = 5,
                         juce::Colour litColour = Palette::ledRedLit,
                         juce::Colour glowColour = Palette::ledRedGlow,
                         juce::Colour unlitColour = Palette::ledRedUnlit)
        : title (std::move (titleText)),
          digitCount (numDigits),
          colLit (litColour),
          colGlow (glowColour),
          colUnlit (unlitColour)
    {
        setInterceptsMouseClicks (false, false);
    }

    void setText (const juce::String& newText)
    {
        if (displayText != newText)
        {
            displayText = newText;
            repaint();
        }
    }

    void setColours (juce::Colour lit, juce::Colour glow, juce::Colour unlit)
    {
        if (colLit != lit)
        {
            colLit = lit;
            colGlow = glow;
            colUnlit = unlit;
            repaint();
        }
    }

    void paint (juce::Graphics& g) override
    {
        auto b = getLocalBounds().toFloat();

        // Label header above digits
        auto headerArea = b.removeFromTop (16.0f);
        g.setColour (Palette::silkWhite.withAlpha (0.78f));
        g.setFont (juce::FontOptions (10.5f, juce::Font::bold));
        g.drawText (title, headerArea, juce::Justification::centredLeft, false);

        // Recessed smoked glass LED window
        g.setColour (Palette::displayBg);
        g.fillRoundedRectangle (b, 3.0f);
        g.setColour (juce::Colour (0xFF2B3038));
        g.drawRoundedRectangle (b.reduced (0.5f), 3.0f, 1.0f);

        // Parse string into per-digit char + decimal point flag
        struct Cell { char ch = ' '; bool dp = false; };
        std::vector<Cell> cells (static_cast<size_t> (digitCount));

        // Walk characters right-to-left or left-to-right; attach '.' to preceding digit
        std::vector<Cell> parsed;
        for (int i = 0; i < displayText.length(); ++i)
        {
            const char c = static_cast<char> (displayText[i]);
            if (c == '.' && ! parsed.empty() && ! parsed.back().dp)
            {
                parsed.back().dp = true;
            }
            else
            {
                parsed.push_back ({ c, false });
            }
        }

        // Right-align parsed cells into digitCount slots
        const int nParsed = static_cast<int> (parsed.size());
        const int offset = digitCount - nParsed;
        for (int i = 0; i < nParsed; ++i)
        {
            const int dest = offset + i;
            if (dest >= 0 && dest < digitCount)
                cells[static_cast<size_t> (dest)] = parsed[static_cast<size_t> (i)];
        }

        auto inner = b.reduced (6.0f, 5.0f);
        const float cellW = inner.getWidth() / static_cast<float> (digitCount);
        const float cellH = inner.getHeight();

        for (int i = 0; i < digitCount; ++i)
        {
            auto cellBounds = juce::Rectangle<float> (inner.getX() + static_cast<float> (i) * cellW,
                                                      inner.getY(), cellW, cellH);
            drawDigit (g, cellBounds.reduced (2.0f, 0.5f),
                       cells[static_cast<size_t> (i)].ch,
                       cells[static_cast<size_t> (i)].dp);
        }
    }

private:
    static uint8_t getSegmentMask (char c) noexcept
    {
        // Bit layout: 0=A(top), 1=B(topR), 2=C(botR), 3=D(bot), 4=E(botL), 5=F(topL), 6=G(mid)
        switch (c)
        {
            case '0': return 0b0111111;
            case '1': return 0b0000110;
            case '2': return 0b1011011;
            case '3': return 0b1001111;
            case '4': return 0b1100110;
            case '5': return 0b1101101;
            case '6': return 0b1111101;
            case '7': return 0b0000111;
            case '8': return 0b1111111;
            case '9': return 0b1101111;
            case '-': return 0b1000000;
            case 'H': return 0b1110110;
            case 'O': return 0b0111111;
            case 'L': return 0b0111000;
            case 'd': return 0b1011110;
            case 'D': return 0b1011110;
            case 'F': return 0b1110001;
            case 'E': return 0b1111001;
            case 'r': return 0b1010000;
            case 'P': return 0b1110011;
            case 'A': return 0b1110111;
            case 'C': return 0b0111001;
            case 'S': return 0b1101101;
            case 'k': return 0b1110101;
            case 'K': return 0b1110101;
            case 'n': return 0b1010100;
            case 'u': return 0b0011100;
            case ' ': default: return 0;
        }
    }

    void drawDigit (juce::Graphics& g, juce::Rectangle<float> r, char ch, bool hasDot) const
    {
        const uint8_t mask = getSegmentMask (ch);
        const float w = r.getWidth() - 3.5f; // leave space for decimal dot
        const float h = r.getHeight();
        const float x = r.getX();
        const float y = r.getY();
        const float t = std::max (2.0f, std::min (w * 0.20f, h * 0.115f));
        const float gap = t * 0.28f;
        const float slant = h * 0.075f; // classic 1982 LED italic tilt

        auto makeHoriz = [&] (float sx, float sy, float len)
        {
            juce::Path p;
            const float halfT = t * 0.5f;
            p.startNewSubPath (sx, sy);
            p.lineTo (sx + halfT, sy - halfT);
            p.lineTo (sx + len - halfT, sy - halfT);
            p.lineTo (sx + len, sy);
            p.lineTo (sx + len - halfT, sy + halfT);
            p.lineTo (sx + halfT, sy + halfT);
            p.closeSubPath();
            return p;
        };

        auto makeVert = [&] (float sx, float sy, float len, float dxBot)
        {
            juce::Path p;
            const float halfT = t * 0.5f;
            const float mx = dxBot * 0.5f;
            p.startNewSubPath (sx, sy);
            p.lineTo (sx + halfT, sy + halfT);
            p.lineTo (sx + halfT + dxBot, sy + len - halfT);
            p.lineTo (sx + dxBot, sy + len);
            p.lineTo (sx - halfT + dxBot, sy + len - halfT);
            p.lineTo (sx - halfT, sy + halfT);
            p.closeSubPath();
            juce::ignoreUnused (mx);
            return p;
        };

        const float midY = y + h * 0.5f;
        const float halfH = h * 0.5f - t * 0.5f;
        const float topX = x + slant;
        const float midX = x + slant * 0.5f;
        const float botX = x;
        const float segW = std::max (4.0f, w - slant);

        std::array<juce::Path, 7> segs;
        segs[0] = makeHoriz (topX + gap, y + t * 0.5f, segW - 2.0f * gap);                       // A (top)
        segs[1] = makeVert  (topX + segW, y + t * 0.5f + gap, halfH - 2.0f * gap, -slant * 0.5f);// B (topR)
        segs[2] = makeVert  (midX + segW, midY + gap, halfH - 2.0f * gap, -slant * 0.5f);        // C (botR)
        segs[3] = makeHoriz (botX + gap, y + h - t * 0.5f, segW - 2.0f * gap);                   // D (bot)
        segs[4] = makeVert  (midX, midY + gap, halfH - 2.0f * gap, -slant * 0.5f);               // E (botL)
        segs[5] = makeVert  (topX, y + t * 0.5f + gap, halfH - 2.0f * gap, -slant * 0.5f);       // F (topL)
        segs[6] = makeHoriz (midX + gap, midY, segW - 2.0f * gap);                               // G (mid)

        for (int s = 0; s < 7; ++s)
        {
            const bool lit = ((mask >> s) & 1u) != 0u;
            if (lit)
            {
                g.setColour (colGlow);
                g.strokePath (segs[static_cast<size_t> (s)], juce::PathStrokeType (2.6f));
                g.setColour (colLit);
                g.fillPath (segs[static_cast<size_t> (s)]);
            }
            else
            {
                g.setColour (colUnlit);
                g.fillPath (segs[static_cast<size_t> (s)]);
            }
        }

        // Decimal point LED
        const float dotR = std::max (1.4f, t * 0.52f);
        const float dotX = r.getRight() - dotR * 1.3f;
        const float dotY = y + h - dotR * 1.15f;
        if (hasDot)
        {
            g.setColour (colGlow);
            g.fillEllipse (dotX - dotR * 1.8f, dotY - dotR * 1.8f, dotR * 3.6f, dotR * 3.6f);
            g.setColour (colLit);
            g.fillEllipse (dotX - dotR, dotY - dotR, dotR * 2.0f, dotR * 2.0f);
        }
        else
        {
            g.setColour (colUnlit);
            g.fillEllipse (dotX - dotR, dotY - dotR, dotR * 2.0f, dotR * 2.0f);
        }
    }

    juce::String title;
    int digitCount = 5;
    juce::String displayText;
    juce::Colour colLit, colGlow, colUnlit;
};

//==============================================================================
// 12-Segment LED Peak Bar Meter (classic QRS front-panel input peak meter)
class LedPeakMeter : public juce::Component
{
public:
    explicit LedPeakMeter (juce::String labelText = "INPUT PEAK")
        : label (std::move (labelText))
    {
        setInterceptsMouseClicks (false, false);
    }

    // Call from UI timer (~30 Hz) with newly consumed peak linear amplitude
    void pushPeakLinear (float peakLin, float dtSeconds)
    {
        const float db = juce::Decibels::gainToDecibels (peakLin, -60.0f);

        if (db >= currentDb)
            currentDb = db;
        else
            currentDb = std::max (-60.0f, currentDb - 26.0f * dtSeconds);

        if (db >= peakHoldDb)
        {
            peakHoldDb = db;
            peakHoldTimer = 1.1f;
        }
        else
        {
            peakHoldTimer -= dtSeconds;
            if (peakHoldTimer <= 0.0f)
                peakHoldDb = std::max (currentDb, peakHoldDb - 18.0f * dtSeconds);
        }

        repaint();
    }

    void paint (juce::Graphics& g) override
    {
        auto b = getLocalBounds().toFloat();

        // Top label
        auto header = b.removeFromTop (15.0f);
        g.setColour (Palette::silkWhite.withAlpha (0.80f));
        g.setFont (juce::FontOptions (9.5f, juce::Font::bold));
        g.drawText (label, header, juce::Justification::centred, false);

        // Recessed LED strip housing
        auto housing = b.reduced (2.0f, 1.0f);
        g.setColour (Palette::displayBg);
        g.fillRoundedRectangle (housing, 3.0f);
        g.setColour (juce::Colour (0xFF2B3038));
        g.drawRoundedRectangle (housing.reduced (0.5f), 3.0f, 1.0f);

        static constexpr int kNumLeds = 12;
        static constexpr std::array<float, kNumLeds> thresholdsDb {{
            -36.0f, -30.0f, -24.0f, -18.0f, -14.0f, -10.0f,
             -7.0f,  -5.0f,  -3.0f,  -1.5f,   0.0f,   1.5f
        }};

        auto inner = housing.reduced (4.0f, 4.0f);
        const float gap = 2.5f;
        const float segH = (inner.getHeight() - gap * (kNumLeds - 1)) / static_cast<float> (kNumLeds);

        for (int i = 0; i < kNumLeds; ++i)
        {
            // Bottom = index 0 (-36 dB), Top = index 11 (OVER)
            const int rev = (kNumLeds - 1) - i;
            const float y = inner.getY() + static_cast<float> (rev) * (segH + gap);
            auto ledRect = juce::Rectangle<float> (inner.getX(), y, inner.getWidth(), segH);

            const float th = thresholdsDb[static_cast<size_t> (i)];
            const bool isLit = (currentDb >= th);
            const bool isHold = (peakHoldDb >= th && (i == kNumLeds - 1 || peakHoldDb < thresholdsDb[static_cast<size_t> (i + 1)]));

            juce::Colour litCol, glowCol, unlitCol;
            if (i >= 10)
            {
                litCol = Palette::ledRedLit;
                glowCol = Palette::ledRedGlow;
                unlitCol = Palette::ledRedUnlit;
            }
            else if (i >= 7)
            {
                litCol = Palette::ledAmberLit;
                glowCol = Palette::ledAmberGlow;
                unlitCol = Palette::ledAmberUnlit;
            }
            else
            {
                litCol = Palette::ledGreenLit;
                glowCol = Palette::ledGreenGlow;
                unlitCol = Palette::ledGreenUnlit;
            }

            if (isLit || isHold)
            {
                g.setColour (glowCol);
                g.fillRoundedRectangle (ledRect.expanded (1.5f), 2.0f);
                g.setColour (litCol);
                g.fillRoundedRectangle (ledRect, 1.5f);
            }
            else
            {
                g.setColour (unlitCol);
                g.fillRoundedRectangle (ledRect, 1.5f);
            }
        }
    }

private:
    juce::String label;
    float currentDb = -60.0f;
    float peakHoldDb = -60.0f;
    float peakHoldTimer = 0.0f;
};

//==============================================================================
// Tactile 1982 German Studio Illuminated Pushbutton (FREEZE, VINTAGE '82, etc.)
class RackPushButton : public juce::Button
{
public:
    RackPushButton (juce::String buttonText,
                    juce::Colour onLedColour,
                    juce::Colour onGlowColour,
                    juce::Colour offLedColour = Palette::ledRedUnlit,
                    juce::String offSubText = {},
                    juce::String onSubText = {})
        : juce::Button (buttonText),
          mainText (std::move (buttonText)),
          subOff (std::move (offSubText)),
          subOn (std::move (onSubText)),
          ledOn (onLedColour),
          glowOn (onGlowColour),
          ledOff (offLedColour)
    {
        setClickingTogglesState (true);
    }

    void paintButton (juce::Graphics& g, bool isMouseOver, bool isButtonDown) override
    {
        auto b = getLocalBounds().toFloat().reduced (1.0f);
        const bool active = getToggleState();

        // Outer recessed bezel
        g.setColour (juce::Colour (0xFF0A0C0E));
        g.fillRoundedRectangle (b, 4.0f);

        auto cap = b.reduced (2.0f);
        if (isButtonDown)
            cap.translate (0.0f, 1.0f);

        // Tactile cap gradient
        const juce::Colour topCol = active ? juce::Colour (0xFF333942)
                                           : (isMouseOver ? juce::Colour (0xFF323740) : juce::Colour (0xFF2B3038));
        const juce::Colour botCol = active ? juce::Colour (0xFF1E2228) : juce::Colour (0xFF1C2026);
        g.setGradientFill (juce::ColourGradient (topCol, cap.getX(), cap.getY(),
                                                 botCol, cap.getX(), cap.getBottom(), false));
        g.fillRoundedRectangle (cap, 3.0f);

        g.setColour (active ? ledOn.withAlpha (0.55f) : juce::Colour (0xFF474E59).withAlpha (0.55f));
        g.drawRoundedRectangle (cap.reduced (0.5f), 3.0f, 1.0f);

        // Embedded horizontal LED bar at top of cap
        auto ledBar = juce::Rectangle<float> (cap.getCentreX() - 14.0f, cap.getY() + 5.5f, 28.0f, 4.0f);
        if (active)
        {
            g.setColour (glowOn);
            g.fillRoundedRectangle (ledBar.expanded (3.0f, 2.5f), 3.0f);
            g.setColour (ledOn);
            g.fillRoundedRectangle (ledBar, 1.5f);
        }
        else
        {
            g.setColour (ledOff);
            g.fillRoundedRectangle (ledBar, 1.5f);
        }

        // Silkscreen legend on cap
        auto textArea = cap.withTrimmedTop (11.0f);
        if (subOff.isNotEmpty() || subOn.isNotEmpty())
        {
            auto topLine = textArea.removeFromTop (textArea.getHeight() * 0.56f);
            g.setColour (active ? Palette::silkWhite : Palette::silkWhite.withAlpha (0.85f));
            g.setFont (juce::FontOptions (10.5f, juce::Font::bold));
            g.drawText (mainText, topLine, juce::Justification::centred, false);

            g.setColour (active ? ledOn : Palette::silkMuted);
            g.setFont (juce::FontOptions (8.5f, juce::Font::bold));
            g.drawText (active ? subOn : subOff, textArea, juce::Justification::centredTop, false);
        }
        else
        {
            g.setColour (active ? ledOn.brighter (0.25f) : Palette::silkWhite.withAlpha (0.88f));
            g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
            g.drawText (mainText, textArea, juce::Justification::centred, false);
        }
    }

private:
    juce::String mainText, subOff, subOn;
    juce::Colour ledOn, glowOn, ledOff;
};

//==============================================================================
// Mini Telemetry Display: 3-Band RT60 Decay Contour + Early Reflection Impulses
class DecayContourDisplay : public juce::Component
{
public:
    DecayContourDisplay()
    {
        setInterceptsMouseClicks (false, false);
    }

    void updateState (float decaySec, float lowMult, float lowFreqHz,
                      float highMult, float highFreqHz,
                      float preDelayMs, float firstReflMs, float firstReflLvl01,
                      bool vintage, bool frozen)
    {
        if (std::abs (decay - decaySec) > 0.001f ||
            std::abs (loM - lowMult) > 0.001f ||
            std::abs (loF - lowFreqHz) > 0.5f ||
            std::abs (hiM - highMult) > 0.001f ||
            std::abs (hiF - highFreqHz) > 1.0f ||
            std::abs (preDly - preDelayMs) > 0.1f ||
            std::abs (firstDly - firstReflMs) > 0.1f ||
            std::abs (firstLvl - firstReflLvl01) > 0.005f ||
            isVintage != vintage ||
            isFrozen != frozen)
        {
            decay = decaySec;
            loM = lowMult;
            loF = lowFreqHz;
            hiM = highMult;
            hiF = highFreqHz;
            preDly = preDelayMs;
            firstDly = firstReflMs;
            firstLvl = firstReflLvl01;
            isVintage = vintage;
            isFrozen = frozen;
            repaint();
        }
    }

    void paint (juce::Graphics& g) override
    {
        auto b = getLocalBounds().toFloat();

        // Title header
        auto header = b.removeFromTop (15.0f);
        g.setColour (Palette::silkWhite.withAlpha (0.78f));
        g.setFont (juce::FontOptions (10.5f, juce::Font::bold));
        g.drawText ("RT60", header, juce::Justification::centredLeft, false);

        // Recessed smoked acrylic screen
        g.setColour (Palette::displayBg);
        g.fillRoundedRectangle (b, 3.0f);
        g.setColour (juce::Colour (0xFF2B3038));
        g.drawRoundedRectangle (b.reduced (0.5f), 3.0f, 1.0f);

        auto plot = b.reduced (6.0f, 5.0f);

        // Subtle log-frequency grid lines: 100 Hz, 1 kHz, 10 kHz
        const float minLogF = std::log10 (30.0f);
        const float maxLogF = std::log10 (20000.0f);
        auto freqToX = [&] (float hz)
        {
            const float norm = (std::log10 (juce::jlimit (30.0f, 20000.0f, hz)) - minLogF) / (maxLogF - minLogF);
            return plot.getX() + norm * plot.getWidth();
        };

        g.setColour (juce::Colour (0xFF241616));
        for (float f : { 100.0f, 1000.0f, 10000.0f })
        {
            const float x = freqToX (f);
            g.drawVerticalLine (static_cast<int> (std::round (x)), plot.getY(), plot.getBottom());
        }
        // Midline reference (1.0x)
        const float midY = plot.getY() + plot.getHeight() * 0.50f;
        g.drawHorizontalLine (static_cast<int> (std::round (midY)), plot.getX(), plot.getRight());

        // Vintage ~13.5 kHz Nyquist brickwall shaded zone
        if (isVintage)
        {
            const float cutX = freqToX (13500.0f);
            g.setColour (juce::Colour (0x26FF8822));
            g.fillRect (cutX, plot.getY(), plot.getRight() - cutX, plot.getHeight());
            g.setColour (juce::Colour (0x66FF9E22));
            g.drawVerticalLine (static_cast<int> (std::round (cutX)), plot.getY(), plot.getBottom());
        }

        // Draw early reflection impulse ticks along bottom (representing First Refl vs Pre-Delay)
        if (! isFrozen)
        {
            const float maxMs = 260.0f;
            const float erX = plot.getX() + juce::jlimit (0.0f, 0.92f, firstDly / maxMs) * plot.getWidth();
            const float erH = std::max (2.0f, firstLvl * plot.getHeight() * 0.34f);

            g.setColour (Palette::ledAmberLit.withAlpha (0.45f));
            for (int k = 0; k < 5; ++k)
            {
                const float tx = erX + static_cast<float> (k) * 5.5f;
                if (tx < plot.getRight() - 2.0f)
                {
                    const float h = erH * std::pow (0.76f, static_cast<float> (k));
                    g.drawLine (tx, plot.getBottom(), tx, plot.getBottom() - h, 1.3f);
                }
            }

            // Pre-delay onset marker
            const float pdX = plot.getX() + juce::jlimit (0.0f, 0.96f, preDly / maxMs) * plot.getWidth();
            g.setColour (Palette::ledRedLit.withAlpha (0.35f));
            g.drawLine (pdX, plot.getBottom(), pdX, plot.getBottom() - plot.getHeight() * 0.25f, 1.0f);
        }

        // Build smooth 3-band RT60 response curve (log-time relative to mid RT60, plus overall decay height)
        juce::Path curve;
        constexpr int numPts = 64;
        for (int i = 0; i < numPts; ++i)
        {
            const float t = static_cast<float> (i) / static_cast<float> (numPts - 1);
            const float hz = std::pow (10.0f, minLogF + t * (maxLogF - minLogF));

            float yNorm = 0.5f;
            if (isFrozen)
            {
                yNorm = 0.88f; // flat infinite hold
            }
            else
            {
                // Smooth 1st-order shelf transition approximation in log-RT60 domain
                const float loWeight = 1.0f / (1.0f + (hz / std::max (20.0f, loF)));
                const float hiWeight = 1.0f / (1.0f + (std::max (500.0f, hiF) / hz));
                float effRt = decay * std::pow (loM, loWeight) * std::pow (hiM, hiWeight);

                // Vintage mode natural HF rolloff above 13.5 kHz
                if (isVintage && hz > 11000.0f)
                {
                    const float roll = std::pow (11000.0f / hz, 2.2f);
                    effRt *= roll;
                }

                // Map log10(effRt) from [0.05 s .. 100 s] into [0.06 .. 0.94]
                const float minLogT = std::log10 (0.05f);
                const float maxLogT = std::log10 (100.0f);
                yNorm = juce::jlimit (0.06f, 0.94f, (std::log10 (std::max (0.05f, effRt)) - minLogT) / (maxLogT - minLogT));
            }

            const float px = plot.getX() + t * plot.getWidth();
            const float py = plot.getBottom() - yNorm * plot.getHeight();
            if (i == 0)
                curve.startNewSubPath (px, py);
            else
                curve.lineTo (px, py);
        }

        const auto lineCol = isFrozen ? Palette::ledRedLit
                                      : (isVintage ? Palette::ledAmberLit : Palette::ledGreenLit);
        const auto glowCol = isFrozen ? Palette::ledRedGlow
                                      : (isVintage ? Palette::ledAmberGlow : Palette::ledGreenGlow);

        // Under-curve subtle fill
        juce::Path fillPath (curve);
        fillPath.lineTo (plot.getRight(), plot.getBottom());
        fillPath.lineTo (plot.getX(), plot.getBottom());
        fillPath.closeSubPath();
        g.setColour (lineCol.withAlpha (0.11f));
        g.fillPath (fillPath);

        // Glow + crisp trace
        g.setColour (glowCol);
        g.strokePath (curve, juce::PathStrokeType (3.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour (lineCol);
        g.strokePath (curve, juce::PathStrokeType (1.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        // Subtle status tag inside corner
        g.setFont (juce::FontOptions (8.5f, juce::Font::bold));
        if (isFrozen)
        {
            g.setColour (Palette::ledRedLit);
            g.drawText ("FREEZE HOLD", plot.reduced (2.0f), juce::Justification::bottomRight, false);
        }
        else
        {
            g.setColour (Palette::silkDim);
            g.drawText (isVintage ? "32.8k / 12-BIT" : "FULL BW / 64-BIT",
                        plot.reduced (2.0f), juce::Justification::topRight, false);
        }
    }

private:
    float decay = 2.3f;
    float loM = 1.35f, loF = 250.0f;
    float hiM = 0.55f, hiF = 4200.0f;
    float preDly = 22.0f, firstDly = 14.0f, firstLvl = 0.55f;
    bool isVintage = true;
    bool isFrozen = false;
};

//==============================================================================
// Self-contained Rotary Control with top silkscreen label + bottom live readout
class RackKnobControl : public juce::Component
{
public:
    RackKnobControl (juce::AudioProcessorValueTreeState& apvts,
                     const juce::String& paramId,
                     juce::String labelText,
                     juce::Colour accentColour)
        : label (std::move (labelText)),
          accent (accentColour)
    {
        slider.setSliderStyle (juce::Slider::RotaryVerticalDrag);
        slider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        slider.setRotaryParameters (juce::MathConstants<float>::pi * 1.25f,
                                    juce::MathConstants<float>::pi * 2.75f, true);
        slider.setColour (juce::Slider::thumbColourId, accent);
        slider.setDoubleClickReturnValue (true, apvts.getParameter (paramId)->convertFrom0to1 (
                                                    apvts.getParameter (paramId)->getDefaultValue()));
        addAndMakeVisible (slider);

        valueLabel.setJustificationType (juce::Justification::centred);
        valueLabel.setColour (juce::Label::textColourId, Palette::silkWhite.withAlpha (0.95f));
        valueLabel.setFont (juce::FontOptions (11.5f));
        valueLabel.setInterceptsMouseClicks (false, false);
        addAndMakeVisible (valueLabel);

        attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (apvts, paramId, slider);

        param = apvts.getParameter (paramId);
        slider.onValueChange = [this] { updateValueLabel(); };
        updateValueLabel();
    }

    void updateValueLabel()
    {
        if (param != nullptr)
            valueLabel.setText (param->getCurrentValueAsText(), juce::dontSendNotification);
    }

    void paint (juce::Graphics& g) override
    {
        auto top = getLocalBounds().removeFromTop (17);
        g.setColour (Palette::silkWhite.withAlpha (0.88f));
        g.setFont (juce::FontOptions (11.5f, juce::Font::bold));
        g.drawText (label, top, juce::Justification::centred, false);
    }

    void resized() override
    {
        auto b = getLocalBounds();
        b.removeFromTop (17);
        auto valArea = b.removeFromBottom (16);
        slider.setBounds (b);
        valueLabel.setBounds (valArea);
    }

    juce::Slider& getSlider() noexcept { return slider; }

private:
    juce::String label;
    juce::Colour accent;
    juce::RangedAudioParameter* param = nullptr;
    juce::Slider slider;
    juce::Label valueLabel;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
};

//==============================================================================
// Custom Vector Left / Right Step Button (never truncates to "...")
class PresetStepButton : public juce::Button
{
public:
    explicit PresetStepButton (bool pointsRight)
        : juce::Button (pointsRight ? "NextPreset" : "PrevPreset"),
          isRight (pointsRight)
    {
    }

    void paintButton (juce::Graphics& g, bool isOver, bool isDown) override
    {
        auto b = getLocalBounds().toFloat().reduced (0.5f);
        auto fill = isDown ? juce::Colour (0xFF333942)
                           : (isOver ? juce::Colour (0xFF2E343D) : juce::Colour (0xFF232830));
        g.setColour (fill);
        g.fillRoundedRectangle (b, 3.0f);

        g.setColour (isOver ? Palette::ledAmberLit.withAlpha (0.75f) : Palette::panelDivider);
        g.drawRoundedRectangle (b, 3.0f, 1.0f);

        // Crisp centered vector chevron arrow
        const float cx = b.getCentreX();
        const float cy = b.getCentreY();
        const float dx = 3.2f;
        const float dy = 4.2f;

        juce::Path arrow;
        if (isRight)
        {
            arrow.startNewSubPath (cx - dx * 0.6f, cy - dy);
            arrow.lineTo (cx + dx * 0.8f, cy);
            arrow.lineTo (cx - dx * 0.6f, cy + dy);
        }
        else
        {
            arrow.startNewSubPath (cx + dx * 0.6f, cy - dy);
            arrow.lineTo (cx - dx * 0.8f, cy);
            arrow.lineTo (cx + dx * 0.6f, cy + dy);
        }

        g.setColour (isOver ? Palette::ledAmberLit : Palette::silkWhite.withAlpha (0.88f));
        g.strokePath (arrow, juce::PathStrokeType (1.8f, juce::PathStrokeType::mitered, juce::PathStrokeType::rounded));
    }

private:
    bool isRight = false;
};

//==============================================================================
// Recessed Preset Selector Button (amber LED readout + down chevron, matching Haba the Jut preset bar)
class PresetSelectorButton : public juce::Button
{
public:
    PresetSelectorButton() : juce::Button ("PresetSelector") {}

    void paintButton (juce::Graphics& g, bool isOver, bool isDown) override
    {
        auto b = getLocalBounds().toFloat().reduced (0.5f);
        auto fill = isDown ? juce::Colour (0xFF14181D)
                           : (isOver ? juce::Colour (0xFF101318) : Palette::displayBg);
        g.setColour (fill);
        g.fillRoundedRectangle (b, 3.0f);

        g.setColour (isOver ? Palette::ledAmberLit.withAlpha (0.75f) : Palette::displayBezel);
        g.drawRoundedRectangle (b, 3.0f, 1.0f);

        auto textArea = b.withTrimmedLeft (8.0f).withTrimmedRight (20.0f);
        g.setColour (Palette::ledAmberLit);
        g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
        g.drawFittedText (getButtonText(), textArea.toNearestInt(), juce::Justification::centredLeft, 1);

        // Downward chevron arrow
        const float cx = b.getRight() - 10.5f;
        const float cy = b.getCentreY();
        juce::Path chevron;
        chevron.startNewSubPath (cx - 3.5f, cy - 1.8f);
        chevron.lineTo (cx, cy + 2.2f);
        chevron.lineTo (cx + 3.5f, cy - 1.8f);
        g.setColour (Palette::ledAmberLit.withAlpha (0.9f));
        g.strokePath (chevron, juce::PathStrokeType (1.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }
};

//==============================================================================
// Compact Rack Action Button ("SAVE")
class RackActionButton : public juce::Button
{
public:
    explicit RackActionButton (juce::String buttonText)
        : juce::Button (buttonText), label (std::move (buttonText))
    {
    }

    void paintButton (juce::Graphics& g, bool isOver, bool isDown) override
    {
        auto b = getLocalBounds().toFloat().reduced (0.5f);
        auto fill = isDown ? juce::Colour (0xFF333942)
                           : (isOver ? juce::Colour (0xFF2E343D) : juce::Colour (0xFF232830));
        g.setColour (fill);
        g.fillRoundedRectangle (b, 3.0f);

        g.setColour (isOver ? Palette::ledAmberLit.withAlpha (0.75f) : Palette::panelDivider);
        g.drawRoundedRectangle (b, 3.0f, 1.0f);

        g.setColour (isOver ? Palette::ledAmberLit : Palette::silkWhite.withAlpha (0.90f));
        g.setFont (juce::FontOptions (9.5f, juce::Font::bold));
        g.drawText (label, b, juce::Justification::centred, false);
    }

private:
    juce::String label;
};

//==============================================================================
// 4-Plane Orchestral Stage Depth Bus Activity LED Strip: 1/2 · 3/4 · 5/6 · 7/8
class DepthBusLeds : public juce::Component,
                     public juce::SettableTooltipClient
{
public:
    DepthBusLeds()
    {
        setTooltip (juce::String::fromUTF8 ("Stage Depth Inputs: 1/2 Front \xc2\xb7 3/4 Mid-1 \xc2\xb7 5/6 Mid-2 \xc2\xb7 7/8 Far"));
    }

    void pushPlanePeaks (float p0, float p1, float p2, float p3, float dtSeconds)
    {
        const std::array<float, 4> peaks { p0, p1, p2, p3 };
        bool changed = false;

        for (size_t i = 0; i < 4; ++i)
        {
            const float db = juce::Decibels::gainToDecibels (peaks[i], -60.0f);
            const float target = juce::jlimit (0.0f, 1.0f, (db + 48.0f) / 36.0f);
            const float prev = glow[i];
            if (target > glow[i])
                glow[i] = target;
            else
                glow[i] = std::max (0.0f, glow[i] - 2.6f * dtSeconds);

            if (std::abs (glow[i] - prev) > 0.01f)
                changed = true;
        }

        if (changed)
            repaint();
    }

    void paint (juce::Graphics& g) override
    {
        auto b = getLocalBounds().toFloat();
        g.setColour (Palette::displayBg);
        g.fillRoundedRectangle (b, 3.0f);
        g.setColour (juce::Colour (0xFF2B3038));
        g.drawRoundedRectangle (b.reduced (0.5f), 3.0f, 1.0f);

        static constexpr std::array<const char*, 4> labels { "1/2 F", "3/4 M1", "5/6 M2", "7/8 B" };
        const std::array<juce::Colour, 4> litCols {
            Palette::ledGreenLit,
            juce::Colour (0xFFA6E834),
            Palette::ledAmberLit,
            Palette::ledRedLit
        };

        auto inner = b.reduced (4.0f, 2.0f);
        const float cellW = inner.getWidth() / 4.0f;

        for (int i = 0; i < 4; ++i)
        {
            auto cell = juce::Rectangle<float> (inner.getX() + static_cast<float> (i) * cellW,
                                                inner.getY(), cellW, inner.getHeight());
            const float level = glow[static_cast<size_t> (i)];
            const auto col = litCols[static_cast<size_t> (i)];

            const float r = 2.4f;
            const float cx = cell.getX() + 5.0f;
            const float cy = cell.getCentreY();

            if (level > 0.04f)
            {
                g.setColour (col.withAlpha (0.35f * level));
                g.fillEllipse (cx - r * 2.1f, cy - r * 2.1f, r * 4.2f, r * 4.2f);
                g.setColour (col.withAlpha (0.35f + 0.65f * level));
                g.fillEllipse (cx - r, cy - r, r * 2.0f, r * 2.0f);
            }
            else
            {
                g.setColour (col.withAlpha (0.14f));
                g.fillEllipse (cx - r, cy - r, r * 2.0f, r * 2.0f);
            }

            g.setColour (level > 0.04f ? Palette::silkWhite.withAlpha (0.78f + 0.22f * level)
                                       : Palette::silkMuted);
            g.setFont (juce::FontOptions (9.0f, juce::Font::bold));
            g.drawText (labels[static_cast<size_t> (i)],
                        cell.withTrimmedLeft (10.0f),
                        juce::Justification::centredLeft, false);
        }
    }

private:
    std::array<float, 4> glow { 0.0f, 0.0f, 0.0f, 0.0f };
};

//==============================================================================
// Compact Illuminated Header Toggle Button (e.g., Mix LOCK in OUTPUT bay)
class RackMiniToggleButton : public juce::Button
{
public:
    RackMiniToggleButton (juce::String buttonText, juce::Colour accentColour = Palette::ledAmberLit)
        : juce::Button (buttonText), label (std::move (buttonText)), accent (accentColour)
    {
        setClickingTogglesState (true);
    }

    void paintButton (juce::Graphics& g, bool isOver, bool isDown) override
    {
        auto b = getLocalBounds().toFloat().reduced (0.5f);
        const bool active = getToggleState();

        auto fill = active ? accent.withAlpha (0.22f)
                           : (isDown ? juce::Colour (0xFF333942)
                                     : (isOver ? juce::Colour (0xFF2B313A) : juce::Colour (0xFF1D2127)));
        g.setColour (fill);
        g.fillRoundedRectangle (b, 2.5f);

        g.setColour (active ? accent.withAlpha (0.85f)
                            : (isOver ? Palette::silkMuted : Palette::panelDivider));
        g.drawRoundedRectangle (b, 2.5f, 1.0f);

        // Mini LED dot on left
        const float r = 2.0f;
        const float cx = b.getX() + 6.5f;
        const float cy = b.getCentreY();
        if (active)
        {
            g.setColour (accent.withAlpha (0.38f));
            g.fillEllipse (cx - r * 2.0f, cy - r * 2.0f, r * 4.0f, r * 4.0f);
            g.setColour (accent);
            g.fillEllipse (cx - r, cy - r, r * 2.0f, r * 2.0f);
        }
        else
        {
            g.setColour (accent.withAlpha (0.18f));
            g.fillEllipse (cx - r, cy - r, r * 2.0f, r * 2.0f);
        }

        g.setColour (active ? accent.brighter (0.25f) : Palette::silkWhite.withAlpha (0.75f));
        g.setFont (juce::FontOptions (9.0f, juce::Font::bold));
        g.drawText (label, b.withTrimmedLeft (10.0f), juce::Justification::centred, false);
    }

private:
    juce::String label;
    juce::Colour accent;
};

} // namespace QrsUi
