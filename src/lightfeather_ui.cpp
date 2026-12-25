#include "lightfeather_ui.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>

namespace lightfeather {
namespace ui {
namespace {

// ------------------------------------------------------------
// UI chrome geometry, animation and palette constants
// Pixels for geometry, seconds for animation, 0..1 for alpha.
// Theme colors and layout metrics remain configurable by the host.
// ------------------------------------------------------------

// Shared pulse and item frame
constexpr float kPulseMidpoint = 0.5f;
constexpr float kPulseAmplitude = 0.5f;
constexpr float kBorderThickness = 1.0f;
constexpr int kGlowLayers = 3;
constexpr float kGlowLayerSpread = 2.0f;
constexpr float kGlowVerticalScale = 0.5f;
constexpr float kGlowBaseAlpha = 0.04f;
constexpr float kGlowPulseAlpha = 0.05f;

// Focused item gradient, marker and specular sweep
constexpr int kFocusBandCount = 6;
constexpr float kFocusBandBaseAlpha = 0.34f;
constexpr float kFocusBandAlphaStep = 0.05f;
constexpr float kFocusBandPulseFloor = 0.75f;
constexpr float kFocusBandPulseScale = 0.25f;
constexpr float kFocusAccentBarWidth = 5.0f;
constexpr float kFocusMarkerBaseWidth = 4.0f;
constexpr float kFocusMarkerPulseWidth = 2.0f;
constexpr float kFocusMarkerRightInset = 7.0f;
constexpr float kFocusMarkerHeight = 3.0f;
constexpr float kFocusSweepSpeed = 0.35f;
constexpr float kFocusSweepPeriod = 1.25f;
constexpr float kFocusSweepLeadIn = 0.15f;
constexpr float kFocusSweepBandStep = 10.0f;
constexpr float kFocusSweepBandWidth = 20.0f;
constexpr float kFocusSweepBandAlpha = 0.05f;
constexpr float kHoverFillAlpha = 0.06f;

// Panel shadow, glow, border, inner hairline and corner brackets
constexpr int kPanelShadowLayers = 3;
constexpr float kPanelShadowStep = 2.0f;
constexpr float kPanelShadowBaseAlpha = 0.10f;
constexpr float kPanelGlowOutset = 3.0f;
constexpr float kPanelGlowBaseAlpha = 0.06f;
constexpr float kPanelGlowPulseAlpha = 0.04f;
constexpr float kPanelBorderThickness = 2.0f;
constexpr float kPanelHairlineInset = 5.0f;
constexpr float kPanelHairlineThickness = 1.0f;
constexpr float kPanelHairlineAlpha = 0.25f;
constexpr float kPanelBracketBaseLength = 14.0f;
constexpr float kPanelBracketPulseLength = 6.0f;
constexpr float kPanelBracketThickness = 3.0f;
constexpr float kPanelBracketBaseAlpha = 0.60f;
constexpr float kPanelBracketPulseAlpha = 0.40f;
constexpr float kPanelBracketOffset = 1.0f;

// Widget decorations and controls
constexpr float kSeparatorThickness = 2.0f;
constexpr float kSeparatorAlpha = 0.60f;
constexpr float kSelectedUnderlineThickness = 2.0f;
constexpr float kSelectedUnderlineOffset = 4.0f;
constexpr float kControlVerticalInset = 12.0f;
constexpr float kCheckboxBorderThickness = 2.0f;
constexpr float kCheckboxFillInset = 4.0f;
constexpr float kSliderLabelOffsetY = -1.0f;
constexpr float kSliderTrackHeight = 5.0f;
constexpr float kSliderTrackBottomOffset = 7.0f;
constexpr float kSliderStepFraction = 0.05f;
constexpr float kSliderKnobWidth = 6.0f;
constexpr float kSliderKnobHeight = 13.0f;
constexpr float kSliderKnobRise = 4.0f;
constexpr float kSliderKnobOvershoot = 3.0f;
constexpr int kSliderValueBufferSize = 32;
constexpr const char* kSliderValueFormat = "%.2f";
constexpr float kOptionArrowGap = 6.0f;
constexpr float kTogglePillWidth = 46.0f;
constexpr float kTogglePillHeight = 16.0f;
constexpr float kTogglePadding = 2.0f;
constexpr float kTextInputCaretOffsetX = 3.0f;
constexpr float kTextInputCaretInsetY = 7.0f;
constexpr float kTextInputCaretWidth = 2.0f;
constexpr uint32_t kMinPrintableCodepoint = 32;
constexpr float kTabUnderlineHeight = 3.0f;
constexpr float kDropdownArrowGap = 14.0f;

// Overlays and scrolling
constexpr float kModalDimAlpha = 0.60f;
constexpr float kTooltipVerticalPadding = 8.0f;
constexpr float kTooltipOffsetX = 14.0f;
constexpr float kTooltipOffsetY = 18.0f;
constexpr float kTooltipAccentHeight = 2.0f;
constexpr float kTooltipTextOffsetY = 4.0f;
constexpr float kScrollWheelPixels = 48.0f;
constexpr const char* kDefaultScrollId = "scroll";
constexpr float kMinScrollHeight = 1.0f;

// Local palette colors for controls outside the main Theme palette.
constexpr Color kControlFill   { 0.10f, 0.12f, 0.18f, 1.00f };
constexpr Color kToggleOffFill { 0.15f, 0.17f, 0.22f, 1.00f };
constexpr Color kTabFill       { 0.08f, 0.10f, 0.15f, 1.00f };
constexpr Color kTooltipFill   { 0.05f, 0.06f, 0.10f, 0.95f };

// UTF-8 encoding constants for typed text.
constexpr uint32_t kUtf8OneByteLimit = 0x80;
constexpr uint32_t kUtf8TwoByteLimit = 0x800;
constexpr uint32_t kUtf8TwoByteLeadBase = 0xC0;
constexpr uint32_t kUtf8ThreeByteLeadBase = 0xE0;
constexpr int kUtf8ContinuationBits = 6;
constexpr uint32_t kUtf8PayloadMask = 0x3F;

float Clamp01(float v) { return v < 0.0f ? 0.0f : (v > 1.0f ? 1.0f : v); }

bool Contains(float x, float y, float w, float h, int mx, int my) {
    return (float)mx >= x && (float)mx < x + w && (float)my >= y && (float)my < y + h;
}

void AppendWCharUtf8(std::string& out, wchar_t wc) {
    const uint32_t cp = (uint32_t)wc;
    if (cp < kUtf8OneByteLimit) {
        out.push_back((char)cp);
    } else if (cp < kUtf8TwoByteLimit) {
        out.push_back((char)(kUtf8TwoByteLeadBase | (cp >> kUtf8ContinuationBits)));
        out.push_back((char)(kUtf8OneByteLimit | (cp & kUtf8PayloadMask)));
    } else {
        out.push_back((char)(kUtf8ThreeByteLeadBase | (cp >> (kUtf8ContinuationBits * 2))));
        out.push_back((char)(kUtf8OneByteLimit | ((cp >> kUtf8ContinuationBits) & kUtf8PayloadMask)));
        out.push_back((char)(kUtf8OneByteLimit | (cp & kUtf8PayloadMask)));
    }
}

} // namespace

// ------------------------------------------------------------
// Text
// ------------------------------------------------------------
float Ui::TextWidth(const char* text) const { return m_font.Measure(text); }

float Ui::TextHeight() const { return (float)m_font.LineHeight(); }

void Ui::DrawText(const char* text, float x, float y, const Color& color) {
    m_font.Draw(m_canvas, text, x, y, color);
}

// ------------------------------------------------------------
// Lifecycle / layout
// ------------------------------------------------------------
Ui::Ui(Input& input, Canvas& canvas, const Theme& theme)
    : m_input(input), m_canvas(canvas), m_theme(theme), m_font(theme.fontHeight) {
    m_clips.reserve(4);
    m_scrollStack.reserve(4);
    m_scrollOffsets.reserve(8);
}

void Ui::BeginFrame(const NavState& nav) {
    m_nav = nav;
    m_widgetIndex = 0;
    const int count = m_lastWidgetCount > 0 ? m_lastWidgetCount : 1;
    if (m_nav.up) m_focus = (m_focus - 1 + count) % count;
    if (m_nav.down) m_focus = (m_focus + 1) % count;
    m_focus = (std::max)(0, (std::min)(m_focus, count - 1));
}

void Ui::EndFrame() {
    m_lastWidgetCount = m_widgetIndex;
    if (m_widgetIndex > 0) m_focus = (std::max)(0, (std::min)(m_focus, m_widgetIndex - 1));
}

void Ui::BeginColumn(float x, float y, float width) {
    m_cursorX = x;
    m_cursorY = y;
    m_columnWidth = width;
    m_usingRow = false;
    m_rowStartX = x;
    m_rowCellWidth = width;
    m_rowCells = 1;
    m_rowCellsLeft = 1;
}

void Ui::BeginRow(float x, float y, float width, int cells) {
    m_rowCells = (std::max)(1, cells);
    m_rowCellWidth = (width - m_theme.spacing * (float)(m_rowCells - 1)) / (float)m_rowCells;
    m_cursorX = x;
    m_cursorY = y;
    m_columnWidth = width;
    m_rowStartX = x;
    m_rowCellsLeft = m_rowCells;
    m_usingRow = true;
}

void Ui::Spacing(float height) {
    m_cursorY += height >= 0.0f ? height : m_theme.spacing;
}

Ui::RectF Ui::NextItemRect() {
    const float indent = m_indent;
    if (m_usingRow) {
        return { m_cursorX + indent, m_cursorY,
                 (std::max)(1.0f, m_rowCellWidth - indent), m_theme.itemHeight };
    }
    return { m_cursorX + indent, m_cursorY,
             (std::max)(1.0f, m_columnWidth - indent), m_theme.itemHeight };
}

void Ui::AdvanceItem() {
    if (m_usingRow) {
        m_cursorX += m_rowCellWidth + m_theme.spacing;
        if (--m_rowCellsLeft <= 0) {
            m_cursorX = m_rowStartX;
            m_cursorY += m_theme.itemHeight + m_theme.spacing;
            m_rowCellsLeft = m_rowCells;
        }
    } else {
        m_cursorY += m_theme.itemHeight + m_theme.spacing;
    }
}

// ------------------------------------------------------------
// Items
// ------------------------------------------------------------
void Ui::DrawItemBackground(const RectF& r, bool focused, bool hovered) {
    // Every item is a framed "cell": dark glass plus a thin border.
    m_canvas.Rect(r.x, r.y, r.w, r.h, m_theme.itemFill);
    const Color border = (hovered || focused) ? m_theme.focus : m_theme.itemBorder;
    m_canvas.Rect(r.x, r.y, r.w, kBorderThickness, border);
    m_canvas.Rect(r.x, r.y + r.h - kBorderThickness, r.w, kBorderThickness, border);
    m_canvas.Rect(r.x, r.y, kBorderThickness, r.h, border);
    m_canvas.Rect(r.x + r.w - kBorderThickness, r.y, kBorderThickness, r.h, border);

    if (focused) {
        const float pulse = kPulseMidpoint + kPulseAmplitude * std::sin(m_time * m_theme.pulseSpeed);
        // Soft outer glow, layered rectangles with falling alpha.
        for (int i = kGlowLayers; i >= 1; --i) {
            const float e = (float)i * kGlowLayerSpread;
            Color glow = m_theme.glow;
            glow.a = kGlowBaseAlpha + kGlowPulseAlpha * pulse * (float)(kGlowLayers + 1 - i);
            m_canvas.Rect(r.x - e, r.y - e * kGlowVerticalScale,
                          r.w + e * 2.0f, r.h + e, glow);
        }
        // Horizontal gradient fill (approximated with bands).
        for (int i = 0; i < kFocusBandCount; ++i) {
            Color fill = m_theme.accent;
            fill.a = (kFocusBandBaseAlpha - kFocusBandAlphaStep * (float)i) *
                     (kFocusBandPulseFloor + kFocusBandPulseScale * pulse);
            m_canvas.Rect(r.x + r.w * (float)i / (float)kFocusBandCount, r.y,
                          r.w / (float)kFocusBandCount + kBorderThickness, r.h, fill);
        }
        m_canvas.Rect(r.x, r.y, kFocusAccentBarWidth, r.h, m_theme.focus);
        const float markerW = kFocusMarkerBaseWidth + kFocusMarkerPulseWidth * pulse;
        m_canvas.Rect(r.x + r.w - kFocusMarkerRightInset - markerW,
                      r.y + r.h * kPulseMidpoint - kFocusMarkerHeight * kPulseMidpoint,
                      markerW, kFocusMarkerHeight, m_theme.focus);
        // Moving specular sweep across the focused row.
        const float sweep = std::fmod(m_time * kFocusSweepSpeed, kFocusSweepPeriod) - kFocusSweepLeadIn;
        if (sweep >= 0.0f && sweep <= 1.0f) {
            const float sx = r.x + r.w * sweep;
            for (int i = kGlowLayers; i >= 1; --i) {
                Color band = m_theme.focus;
                band.a = kFocusSweepBandAlpha * (float)(kGlowLayers + 1 - i);
                m_canvas.Rect(sx - (float)i * kFocusSweepBandStep, r.y,
                              kFocusSweepBandWidth, r.h, band);
            }
        }
    } else if (hovered) {
        Color fill = m_theme.text;
        fill.a = kHoverFillAlpha;
        m_canvas.Rect(r.x, r.y, r.w, r.h, fill);
    }
}

void Ui::DrawItemLabel(const RectF& r, const char* label, const Color& color, Align align) {
    const float width = TextWidth(label);
    float x = r.x + m_theme.padding;
    if (align == Align::Center) x = r.x + (r.w - width) * 0.5f;
    else if (align == Align::Right) x = r.x + r.w - m_theme.padding - width;
    DrawText(label, x, r.y + (r.h - TextHeight()) * 0.5f, color);
}

bool Ui::IsVisible(const RectF& rect) const {
    if (m_clips.empty()) return true;
    const ClipRect& c = m_clips.back();
    return rect.x < c.x + c.w && rect.x + rect.w > c.x &&
           rect.y < c.y + c.h && rect.y + rect.h > c.y;
}

bool Ui::Item(const char* label, RectF& out, bool& hovered, const Color& baseColor,
              Align align) {
    out = NextItemRect();
    const bool visible = IsVisible(out);
    hovered = m_enabled && visible &&
              Contains(out.x, out.y, out.w, out.h, m_input.MouseX(), m_input.MouseY());
    const int index = m_widgetIndex++;
    if (hovered) m_focus = index;
    const bool focused = m_enabled && m_focus == index;
    m_lastHovered = hovered;
    m_lastFocused = focused;
    if (visible) {
        DrawItemBackground(out, focused, hovered);
        DrawItemLabel(out, label, m_enabled ? baseColor : m_theme.disabled, align);
    }
    // Keyboard focus auto-scrolls the surrounding view.
    if (focused && !m_scrollStack.empty()) {
        ScrollView& view = m_scrollStack.back();
        if (out.y < view.startY) view.nudge -= (view.startY - out.y);
        else if (out.y + out.h > view.startY + view.height)
            view.nudge += (out.y + out.h) - (view.startY + view.height);
    }
    return focused;
}

bool Ui::Activated(int index, bool hovered) {
    if (!m_enabled) return false;
    const bool accept = (m_focus == index) && m_nav.accept;
    const bool click = hovered && m_input.MousePressed((int)MouseButton::Left);
    return accept || click;
}

bool Ui::AxisStep(int index, float& delta) const {
    if (!m_enabled || m_focus != index) return false;
    delta = (m_nav.right ? 1.0f : 0.0f) - (m_nav.left ? 1.0f : 0.0f);
    return delta != 0.0f;
}

// ------------------------------------------------------------
// Non-interactive widgets
// ------------------------------------------------------------
void Ui::Label(const char* text, Align align) {
    RectF r = NextItemRect();
    DrawItemLabel(r, text, m_enabled ? m_theme.text : m_theme.disabled, align);
    AdvanceItem();
}

void Ui::LabelDim(const char* text, Align align) {
    RectF r = NextItemRect();
    DrawItemLabel(r, text, m_theme.textDim, align);
    AdvanceItem();
}

void Ui::Separator() {
    RectF r = NextItemRect();
    Color c = m_theme.panelBorder;
    c.a = kSeparatorAlpha;
    m_canvas.Rect(r.x + m_theme.padding, r.y + r.h * kPulseMidpoint - kBorderThickness,
                  r.w - m_theme.padding * 2.0f, kSeparatorThickness, c);
    AdvanceItem();
}

void Ui::Panel(float x, float y, float w, float h) {
    // Drop shadow
    for (int i = kPanelShadowLayers; i >= 1; --i) {
        Color shadow = m_theme.shadow;
        shadow.a = kPanelShadowBaseAlpha * (float)(kPanelShadowLayers + 1 - i);
        m_canvas.Rect(x + (float)i * kPanelShadowStep, y + (float)i * kPanelShadowStep, w, h, shadow);
    }
    const float pulse = kPulseMidpoint + kPulseAmplitude * std::sin(m_time * m_theme.pulseSpeed);
    // Outer glow
    Color glow = m_theme.glow;
    glow.a = kPanelGlowBaseAlpha + kPanelGlowPulseAlpha * pulse;
    m_canvas.Rect(x - kPanelGlowOutset, y - kPanelGlowOutset,
                  w + kPanelGlowOutset * 2.0f, h + kPanelGlowOutset * 2.0f, glow);

    m_canvas.Rect(x, y, w, h, m_theme.panel);

    const float b = kPanelBorderThickness;
    m_canvas.Rect(x, y, w, b, m_theme.panelBorder);
    m_canvas.Rect(x, y + h - b, w, b, m_theme.panelBorder);
    m_canvas.Rect(x, y, b, h, m_theme.panelBorder);
    m_canvas.Rect(x + w - b, y, b, h, m_theme.panelBorder);

    // Inner hairline
    Color inner = m_theme.panelBorder;
    inner.a = kPanelHairlineAlpha;
    const float o = kPanelHairlineInset;
    const float t = kPanelHairlineThickness;
    m_canvas.Rect(x + o, y + o, w - o * 2.0f, t, inner);
    m_canvas.Rect(x + o, y + h - o - t, w - o * 2.0f, t, inner);
    m_canvas.Rect(x + o, y + o, t, h - o * 2.0f, inner);
    m_canvas.Rect(x + w - o - t, y + o, t, h - o * 2.0f, inner);

    // Corner brackets, breathing with the pulse.
    const float c = kPanelBracketBaseLength + kPanelBracketPulseLength * pulse;
    const float ct = kPanelBracketThickness;
    const float o2 = kPanelBracketOffset;
    Color bracket = m_theme.focus;
    bracket.a = kPanelBracketBaseAlpha + kPanelBracketPulseAlpha * pulse;
    m_canvas.Rect(x - o2, y - o2, c, ct, bracket);
    m_canvas.Rect(x - o2, y - o2, ct, c, bracket);
    m_canvas.Rect(x + w - c + o2, y - o2, c, ct, bracket);
    m_canvas.Rect(x + w - ct + o2, y - o2, ct, c, bracket);
    m_canvas.Rect(x - o2, y + h - ct + o2, c, ct, bracket);
    m_canvas.Rect(x - o2, y + h - c + o2, ct, c, bracket);
    m_canvas.Rect(x + w - c + o2, y + h - ct + o2, c, ct, bracket);
    m_canvas.Rect(x + w - ct + o2, y + h - c + o2, ct, c, bracket);
}

void Ui::ProgressBar(const char* label, float value01) {
    RectF r = NextItemRect();
    const float v = Clamp01(value01);
    m_canvas.Rect(r.x, r.y, r.w, r.h, kControlFill);
    m_canvas.Rect(r.x, r.y, r.w * v, r.h, m_theme.accent);
    DrawItemLabel(r, label, m_theme.text);
    AdvanceItem();
}

// ------------------------------------------------------------
// Interactive widgets
// ------------------------------------------------------------
bool Ui::Button(const char* label, Align align) {
    RectF r;
    bool hovered = false;
    const int index = m_widgetIndex;
    Item(label, r, hovered, m_theme.text, align);
    const bool activated = Activated(index, hovered);
    // Horizontal focus navigation for button rows (e.g. settings actions).
    if (m_enabled && m_focus == index && !activated && m_lastWidgetCount > 1) {
        if (m_nav.left) {
            m_focus = (m_focus - 1 + m_lastWidgetCount) % m_lastWidgetCount;
            m_nav.left = false;
        } else if (m_nav.right) {
            m_focus = (m_focus + 1) % m_lastWidgetCount;
            m_nav.right = false;
        }
    }
    AdvanceItem();
    return activated;
}

bool Ui::MenuItem(const char* label, bool selected) {
    RectF r;
    bool hovered = false;
    const int index = m_widgetIndex;
    Item(label, r, hovered, selected ? m_theme.focus : m_theme.text);
    if (selected) {
        m_canvas.Rect(r.x + m_theme.padding, r.y + r.h - kSelectedUnderlineOffset,
                      TextWidth(label), kSelectedUnderlineThickness, m_theme.focus);
    }
    const bool activated = Activated(index, hovered);
    AdvanceItem();
    return activated;
}

bool Ui::Checkbox(const char* label, bool& value) {
    RectF r;
    bool hovered = false;
    const int index = m_widgetIndex;
    Item(label, r, hovered, m_theme.text);

    const float box = r.h - kControlVerticalInset;
    const float bx = r.x + r.w - m_theme.padding - box;
    const float by = r.y + (r.h - box) * 0.5f;
    m_canvas.Rect(bx, by, box, box, kControlFill);
    m_canvas.Rect(bx, by, box, kCheckboxBorderThickness, m_theme.panelBorder);
    m_canvas.Rect(bx, by + box - kCheckboxBorderThickness, box, kCheckboxBorderThickness, m_theme.panelBorder);
    m_canvas.Rect(bx, by, kCheckboxBorderThickness, box, m_theme.panelBorder);
    m_canvas.Rect(bx + box - kCheckboxBorderThickness, by, kCheckboxBorderThickness, box, m_theme.panelBorder);
    if (value) {
        const float inset = kCheckboxFillInset;
        m_canvas.Rect(bx + inset, by + inset, box - inset * 2.0f, box - inset * 2.0f,
                      m_theme.focus);
    }

    bool changed = false;
    if (Activated(index, hovered)) {
        value = !value;
        changed = true;
    }
    AdvanceItem();
    return changed;
}

bool Ui::SliderFloat(const char* label, float& value, float minValue, float maxValue) {
    RectF r;
    bool hovered = false;
    // The track lives at the bottom of the row, so the label is top-aligned.
    r = NextItemRect();
    const bool visible = IsVisible(r);
    hovered = m_enabled && visible &&
              Contains(r.x, r.y, r.w, r.h, m_input.MouseX(), m_input.MouseY());
    const int widget = m_widgetIndex++;
    if (hovered) m_focus = widget;
    const bool focused = m_enabled && m_focus == widget;
    m_lastHovered = hovered;
    m_lastFocused = focused;
    if (visible) {
        DrawItemBackground(r, focused, hovered);
        DrawText(label, r.x + m_theme.padding, r.y + kSliderLabelOffsetY,
                 m_enabled ? m_theme.text : m_theme.disabled);
    }

    const float range = maxValue - minValue;
    bool changed = false;
    float delta = 0.0f;
    if (AxisStep(widget, delta) && range > 0.0f) {
        value += delta * range * kSliderStepFraction;
        changed = true;
    }

    const float trackX = r.x + m_theme.padding;
    const float trackW = r.w - m_theme.padding * 2.0f;
    const float trackY = r.y + r.h - kSliderTrackBottomOffset;
    if (hovered && m_input.IsMouseDown((int)MouseButton::Left) && trackW > 0.0f && range > 0.0f) {
        const float t = Clamp01(((float)m_input.MouseX() - trackX) / trackW);
        value = minValue + t * range;
        changed = true;
    }
    value = (std::max)(minValue, (std::min)(value, maxValue));

    const float t = range > 0.0f ? Clamp01((value - minValue) / range) : 0.0f;
    m_canvas.Rect(trackX, trackY, trackW, kSliderTrackHeight, kControlFill);
    m_canvas.Rect(trackX, trackY, trackW * t, kSliderTrackHeight, m_theme.accent);
    m_canvas.Rect(trackX + trackW * t - kSliderKnobOvershoot, trackY - kSliderKnobRise,
                  kSliderKnobWidth, kSliderKnobHeight, m_theme.focus);

    char buf[kSliderValueBufferSize];
    std::snprintf(buf, sizeof(buf), kSliderValueFormat, value);
    DrawText(buf, r.x + r.w - m_theme.padding - TextWidth(buf),
             r.y + kSliderLabelOffsetY, m_theme.textDim);

    AdvanceItem();
    return changed;
}

bool Ui::Option(const char* label, int& index, const char* const* options, int count) {
    if (!options || count <= 0) return false;
    index = (std::max)(0, (std::min)(index, count - 1));

    RectF r;
    bool hovered = false;
    Item(label, r, hovered, m_theme.text);
    const int widget = m_widgetIndex - 1;

    float delta = 0.0f;
    bool changed = false;
    if (AxisStep(widget, delta)) {
        index = ((index + (int)delta) % count + count) % count;
        changed = true;
    }
    if (Activated(widget, hovered)) {
        index = (index + 1) % count;
        changed = true;
    }

    const char* value = options[index];
    const float valueWidth = TextWidth(value);
    const float valueX = r.x + r.w - m_theme.padding - valueWidth;
    const float textY = r.y + (r.h - TextHeight()) * 0.5f;
    DrawText(value, valueX, textY,
             !m_enabled ? m_theme.disabled : (changed ? m_theme.focus : m_theme.accent));
    if (m_focus == widget) {
        DrawText("<", valueX - TextWidth("<") - kOptionArrowGap, textY, m_theme.textDim);
        DrawText(">", valueX + valueWidth + kOptionArrowGap, textY, m_theme.textDim);
    }

    AdvanceItem();
    return changed;
}

bool Ui::SliderInt(const char* label, int& value, int minValue, int maxValue) {
    float f = (float)value;
    const bool changed = SliderFloat(label, f, (float)minValue, (float)maxValue);
    value = (int)(f + (f >= 0.0f ? 0.5f : -0.5f));
    value = (std::max)(minValue, (std::min)(value, maxValue));
    return changed;
}

bool Ui::Toggle(const char* label, bool& value) {
    RectF r;
    bool hovered = false;
    const int index = m_widgetIndex;
    Item(label, r, hovered, m_theme.text);

    const float pillW = kTogglePillWidth;
    const float pillH = kTogglePillHeight;
    const float px = r.x + r.w - m_theme.padding - pillW;
    const float py = r.y + (r.h - pillH) * 0.5f;
    m_canvas.Rect(px, py, pillW, pillH, value ? m_theme.accent : kToggleOffFill);
    const float knob = pillH - kTogglePadding * 2.0f;
    m_canvas.Rect(value ? px + pillW - knob - kTogglePadding : px + kTogglePadding,
                  py + kTogglePadding, knob, knob,
                  value ? m_theme.focus : m_theme.textDim);

    bool changed = false;
    if (Activated(index, hovered)) {
        value = !value;
        changed = true;
    }
    AdvanceItem();
    return changed;
}

bool Ui::TextInput(const char* id, std::string& text) {
    RectF r;
    bool hovered = false;
    const int index = m_widgetIndex;
    Item(id, r, hovered, m_theme.text);

    const bool focused = m_enabled && m_focus == index;
    bool changed = false;
    if (focused) {
        const std::wstring typed = m_input.ConsumeText();
        for (wchar_t wc : typed) {
            if ((uint32_t)wc >= kMinPrintableCodepoint) {
                AppendWCharUtf8(text, wc);
                changed = true;
            }
        }
        m_textFocus = index;
    } else if (m_textFocus == index) {
        m_input.ClearText(); // drop stale buffered text when leaving the field
        m_textFocus = kNoTextFocus;
    }

    const float textW = TextWidth(text.c_str());
    DrawText(text.c_str(), r.x + r.w - m_theme.padding - textW,
             r.y + (r.h - TextHeight()) * 0.5f, m_theme.accent);
    if (focused) {
        m_canvas.Rect(r.x + r.w - m_theme.padding + kTextInputCaretOffsetX,
                      r.y + kTextInputCaretInsetY, kTextInputCaretWidth,
                      r.h - kTextInputCaretInsetY * 2.0f, m_theme.focus);
    }
    AdvanceItem();
    return changed;
}

bool Ui::Tabs(const char* const* labels, int count, int& active) {
    if (!labels || count <= 0) return false;
    active = (std::max)(0, (std::min)(active, count - 1));

    RectF r = NextItemRect();
    const bool visible = IsVisible(r);
    const bool hovered = m_enabled && visible &&
        Contains(r.x, r.y, r.w, r.h, m_input.MouseX(), m_input.MouseY());
    const int widget = m_widgetIndex++;
    if (hovered) m_focus = widget;
    const bool focused = m_enabled && m_focus == widget;
    m_lastHovered = hovered;
    m_lastFocused = focused;

    bool changed = false;
    const float cell = r.w / (float)count;
    if (hovered && m_input.MousePressed((int)MouseButton::Left)) {
        active = (std::max)(0, (std::min)((int)(((float)m_input.MouseX() - r.x) / cell), count - 1));
        changed = true;
    }
    if (focused) {
        if (m_nav.left) { active = (active + count - 1) % count; changed = true; }
        else if (m_nav.right || m_nav.accept) { active = (active + 1) % count; changed = true; }
    }

    if (visible) {
        m_canvas.Rect(r.x, r.y, r.w, r.h, kTabFill);
        for (int i = 0; i < count; ++i) {
            const float cx = r.x + cell * (float)i;
            if (i == active) m_canvas.Rect(cx, r.y, cell, r.h, m_theme.accent);
            if (focused && i == active) {
                m_canvas.Rect(cx, r.y + r.h - kTabUnderlineHeight, cell,
                              kTabUnderlineHeight, m_theme.focus);
            }
            const float tw = TextWidth(labels[i]);
            DrawText(labels[i], cx + (cell - tw) * 0.5f,
                     r.y + (r.h - TextHeight()) * 0.5f,
                     i == active ? m_theme.text : m_theme.textDim);
        }
    }
    AdvanceItem();
    return changed;
}

bool Ui::Dropdown(const char* label, int& index, const char* const* options, int count) {
    if (!options || count <= 0) return false;
    index = (std::max)(0, (std::min)(index, count - 1));

    RectF r;
    bool hovered = false;
    const int header = m_widgetIndex;
    Item(label, r, hovered, m_theme.text);
    if (IsVisible(r)) {
        const char* value = options[index];
        const bool open = m_openDropdown == label;
        DrawText(value, r.x + r.w - m_theme.padding - TextWidth(value) - kDropdownArrowGap,
                 r.y + (r.h - TextHeight()) * 0.5f, m_theme.accent);
        DrawText(open ? "^" : "v", r.x + r.w - m_theme.padding - TextWidth("v"),
                 r.y + (r.h - TextHeight()) * 0.5f, m_theme.textDim);
    }
    bool changed = false;
    if (Activated(header, hovered)) {
        if (m_openDropdown == label) m_openDropdown.clear();
        else m_openDropdown = label;
    }
    AdvanceItem();

    if (m_openDropdown == label) {
        for (int i = 0; i < count; ++i) {
            RectF optionRect;
            bool optionHovered = false;
            const int optionIndex = m_widgetIndex;
            Item(options[i], optionRect, optionHovered,
                 i == index ? m_theme.focus : m_theme.textDim);
            if (Activated(optionIndex, optionHovered)) {
                index = i;
                changed = true;
                m_openDropdown.clear();
            }
            AdvanceItem();
        }
    }
    return changed;
}

// ------------------------------------------------------------
// Overlays: modal backdrop and cursor tooltip
// ------------------------------------------------------------
void Ui::BeginModal(float width, float height) {
    const float cw = (float)m_canvas.Width();
    const float ch = (float)m_canvas.Height();
    m_canvas.Rect(0.0f, 0.0f, cw, ch, { 0.0f, 0.0f, 0.0f, kModalDimAlpha });
    const float x = (cw - width) * 0.5f;
    const float y = (ch - height) * 0.5f;
    Panel(x, y, width, height);
    BeginColumn(x + m_theme.padding, y + m_theme.padding, width - m_theme.padding * 2.0f);
}

void Ui::EndModal() {}

void Ui::Tooltip(const char* text) {
    if (!text || !m_lastHovered) return;
    const float w = TextWidth(text) + m_theme.padding * 2.0f;
    const float h = TextHeight() + kTooltipVerticalPadding;
    float x = (float)m_input.MouseX() + kTooltipOffsetX;
    float y = (float)m_input.MouseY() + kTooltipOffsetY;
    if (x + w > (float)m_canvas.Width()) x = (float)m_canvas.Width() - w;
    if (y + h > (float)m_canvas.Height()) y = (float)m_canvas.Height() - h;
    m_canvas.Rect(x, y, w, h, kTooltipFill);
    m_canvas.Rect(x, y, w, kTooltipAccentHeight, m_theme.accent);
    DrawText(text, x + m_theme.padding, y + kTooltipTextOffsetY, m_theme.text);
}

// ------------------------------------------------------------
// Clipping / scrolling
// ------------------------------------------------------------
// ------------------------------------------------------------
// Clipping and scroll view offset bookkeeping
// ------------------------------------------------------------
void Ui::PushClip(float x, float y, float w, float h) {
    ClipRect clip{ x, y, w, h };
    if (!m_clips.empty()) {
        const ClipRect& parent = m_clips.back();
        const float x1 = (std::max)(clip.x, parent.x);
        const float y1 = (std::max)(clip.y, parent.y);
        const float x2 = (std::min)(clip.x + clip.w, parent.x + parent.w);
        const float y2 = (std::min)(clip.y + clip.h, parent.y + parent.h);
        clip = { x1, y1, (std::max)(0.0f, x2 - x1), (std::max)(0.0f, y2 - y1) };
    }
    m_clips.push_back(clip);
    m_canvas.PushClip(clip.x, clip.y, clip.w, clip.h);
}

void Ui::PopClip() {
    if (m_clips.empty()) return;
    m_clips.pop_back();
    m_canvas.PopClip();
}

bool Ui::BeginScroll(const char* id, float height) {
    if (!id) id = kDefaultScrollId;
    if (height <= 0.0f) height = kMinScrollHeight;
    const float startY = m_cursorY;
    float& offset = m_scrollOffsets[id];

    const bool over = Contains(m_cursorX, startY, m_columnWidth, height,
                               m_input.MouseX(), m_input.MouseY());
    if (over && m_input.WheelDelta() != 0.0f) {
        offset = (std::max)(0.0f, offset - m_input.WheelDelta() * kScrollWheelPixels);
    }

    PushClip(m_cursorX, startY, m_columnWidth, height);
    m_scrollStack.push_back({ id, startY, height, offset, 0.0f });
    m_cursorY = startY - offset;
    return over;
}

void Ui::EndScroll() {
    if (m_scrollStack.empty()) return;
    ScrollView view = m_scrollStack.back();
    m_scrollStack.pop_back();

    const float content = (std::max)(0.0f, (m_cursorY + view.offset) - view.startY - m_theme.spacing);
    float& offset = m_scrollOffsets[view.id];
    const float maxOffset = (std::max)(0.0f, content - view.height);
    offset = (std::max)(0.0f, (std::min)(offset + view.nudge, maxOffset));

    PopClip();
    m_cursorY = view.startY + view.height + m_theme.spacing;
}

float Ui::ScrollOffset(const char* id) const {
    auto it = m_scrollOffsets.find(id ? id : kDefaultScrollId);
    return it == m_scrollOffsets.end() ? 0.0f : it->second;
}

void Ui::ResetScroll(const char* id) { m_scrollOffsets[id ? id : kDefaultScrollId] = 0.0f; }

} // namespace ui
} // namespace lightfeather

