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

float EaseOutCubic(float t) {
    t = Clamp01(t);
    const float inv = 1.0f - t;
    return 1.0f - inv * inv * inv;
}

float Approach(float current, float target, float speed, float dt) {
    const float blend = 1.0f - std::exp(-speed * (std::max)(0.0f, dt));
    return current + (target - current) * blend;
}

Color Alpha(const Color& color, float alpha) {
    return { color.r, color.g, color.b, alpha };
}

Color MixColor(const Color& a, const Color& b, float t) {
    t = Clamp01(t);
    return { a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t,
             a.b + (b.b - a.b) * t, a.a + (b.a - a.a) * t };
}

// The canvas exposes rectangles only, so rounded chrome is assembled from a
// centre cross plus four short pixel strips. This keeps the public backend
// contract unchanged while giving buttons and keycaps a softer silhouette.
void FillRoundedRect(Canvas& canvas, float x, float y, float w, float h,
                     const Color& color, float radius) {
    if (w <= 0.0f || h <= 0.0f || color.a <= 0.0f) return;
    radius = (std::max)(0.0f, (std::min)(radius, (std::min)(w, h) * 0.5f));
    const int r = (int)std::floor(radius);
    if (r <= 0) {
        canvas.Rect(x, y, w, h, color);
        return;
    }
    const float rf = (float)r;
    canvas.Rect(x + rf, y, w - rf * 2.0f, h, color);
    canvas.Rect(x, y + rf, w, h - rf * 2.0f, color);
    for (int i = 0; i < r; ++i) {
        const float dy = rf - ((float)i + 0.5f);
        const float inset = rf - std::sqrt((std::max)(0.0f, rf * rf - dy * dy));
        canvas.Rect(x + inset, y + (float)i, w - inset * 2.0f, 1.0f, color);
        canvas.Rect(x + inset, y + h - (float)i - 1.0f, w - inset * 2.0f, 1.0f, color);
    }
}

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

void Ui::ResetAnimations() {
    m_anims.clear();
    m_lastTime = m_time;
    m_frameDt = 0.016f;
}

Ui::WidgetAnim& Ui::Anim(int index) {
    if (index < 0) index = 0;
    if ((int)m_anims.size() <= index) m_anims.resize((size_t)index + 1);
    return m_anims[(size_t)index];
}

const Ui::WidgetAnim& Ui::Anim(int index) const {
    static const WidgetAnim kEmpty{};
    if (index < 0 || index >= (int)m_anims.size()) return kEmpty;
    return m_anims[(size_t)index];
}

void Ui::StepAnim(int index, bool visible, bool hovered, bool focused, bool mouseDown) {
    WidgetAnim& a = Anim(index);
    const float dt = (std::max)(0.0f, (std::min)(m_frameDt, 0.1f));
    const float hoverTarget = (visible && hovered) ? 1.0f : 0.0f;
    const float focusTarget = (visible && focused) ? 1.0f : 0.0f;
    const float pressTarget = (visible && mouseDown) ? 1.0f : 0.0f;
    a.hover = Approach(a.hover, hoverTarget, 17.0f, dt);
    a.focus = Approach(a.focus, focusTarget, 15.0f, dt);
    a.press = Approach(a.press, pressTarget, 34.0f, dt);
    a.flash = (std::max)(0.0f, a.flash - dt * 5.2f);
}

Ui::RectF Ui::AnimatedRect(const RectF& rect, int animIndex) const {
    const WidgetAnim& a = Anim(animIndex);
    const float press = (std::max)(a.press * 0.78f, a.flash * 0.72f);
    const float lift = -(a.hover * 1.4f + a.focus * 0.8f) + press * 1.25f;
    const float scale = 1.0f - Clamp01(press) * 0.018f;
    const float w = rect.w * scale;
    const float h = rect.h * scale;
    return { rect.x + (rect.w - w) * 0.5f,
             rect.y + (rect.h - h) * 0.5f + lift, w, h };
}

void Ui::BeginFrame(const NavState& nav) {
    m_nav = nav;
    m_widgetIndex = 0;
    const float rawDt = m_time - m_lastTime;
    m_frameDt = (rawDt >= 0.0f && rawDt <= 0.1f) ? rawDt : 0.016f;
    m_lastTime = m_time;
    const int count = m_lastWidgetCount > 0 ? m_lastWidgetCount : 1;
    if (!m_inputBlocked) {
        if (m_nav.up) m_focus = (m_focus - 1 + count) % count;
        if (m_nav.down) m_focus = (m_focus + 1) % count;
    }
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
void Ui::DrawItemBackground(const RectF& rect, bool focused, bool hovered, int animIndex) {
    const WidgetAnim* anim = animIndex >= 0 ? &Anim(animIndex) : nullptr;
    const float hover = anim ? anim->hover : (hovered ? 1.0f : 0.0f);
    const float focus = anim ? anim->focus : (focused ? 1.0f : 0.0f);
    const float press = anim ? anim->press : 0.0f;
    const float flash = anim ? anim->flash : 0.0f;
    const float pulse = 0.5f + 0.5f * std::sin(m_time * m_theme.pulseSpeed);
    const RectF q = AnimatedRect(rect, animIndex);

    // Glass fill warms toward the accent as hover/focus approaches. A short
    // activation flash then pushes it toward ivory and fades back smoothly.
    const float emphasis = (std::max)((std::max)(hover * 0.58f, focus),
                                      flash * 0.88f);
    Color edge = MixColor(m_theme.itemBorder, m_theme.focus, emphasis);
    edge.a = m_theme.itemBorder.a + (1.0f - m_theme.itemBorder.a) * emphasis;
    Color fill = MixColor(m_theme.itemFill, m_theme.accent, focus * 0.11f + hover * 0.055f);
    fill = MixColor(fill, m_theme.text, flash * 0.075f);

    if (focus > 0.005f || flash > 0.005f) {
        for (int i = kGlowLayers; i >= 1; --i) {
            const float e = (float)i * kGlowLayerSpread;
            Color glow = m_theme.glow;
            const float weight = (float)(kGlowLayers + 1 - i) / (float)kGlowLayers;
            glow.a = m_theme.glow.a * weight * (focus * (0.60f + 0.16f * pulse) + flash * 0.42f);
            FillRoundedRect(m_canvas, q.x - e, q.y - e * kGlowVerticalScale,
                            q.w + e * 2.0f, q.h + e, glow, 6.0f + e);
        }
    }

    FillRoundedRect(m_canvas, q.x, q.y, q.w, q.h, edge, 6.0f);
    FillRoundedRect(m_canvas, q.x + kBorderThickness, q.y + kBorderThickness,
                    q.w - kBorderThickness * 2.0f, q.h - kBorderThickness * 2.0f,
                    fill, 5.0f);

    // Focus gradient, moving accent rail, right marker and a restrained sweep.
    if (focus > 0.005f) {
        for (int i = 0; i < kFocusBandCount; ++i) {
            Color band = m_theme.accent;
            const float falloff = 1.0f - (float)i / (float)kFocusBandCount;
            band.a = focus * falloff * (0.085f + 0.025f * pulse);
            m_canvas.Rect(q.x + q.w * (float)i / (float)kFocusBandCount + 2.0f,
                          q.y + 2.0f, q.w / (float)kFocusBandCount + 0.5f,
                          q.h - 4.0f, band);
        }
        const float barW = kFocusAccentBarWidth * focus;
        FillRoundedRect(m_canvas, q.x + 1.5f, q.y + 5.0f, barW, q.h - 10.0f,
                        m_theme.focus, 2.0f);
        const float markerW = 2.0f + kFocusMarkerBaseWidth * focus;
        FillRoundedRect(m_canvas, q.x + q.w - kFocusMarkerRightInset - markerW,
                        q.y + q.h * 0.5f - kFocusMarkerHeight * 0.5f,
                        markerW, kFocusMarkerHeight, m_theme.focus, 1.5f);
        const float sweep = std::fmod(m_time * kFocusSweepSpeed, kFocusSweepPeriod) - kFocusSweepLeadIn;
        if (sweep >= 0.0f && sweep <= 1.0f) {
            const float sx = q.x + q.w * sweep;
            for (int i = 2; i >= 1; --i) {
                Color band = m_theme.focus;
                band.a = focus * kFocusSweepBandAlpha * 1.35f * (float)(3 - i) * 0.5f;
                m_canvas.Rect(sx - (float)i * kFocusSweepBandStep, q.y + 2.0f,
                              kFocusSweepBandWidth, q.h - 4.0f, band);
            }
        }
    } else if (hover > 0.005f) {
        FillRoundedRect(m_canvas, q.x + 1.5f, q.y + 6.0f, 2.2f * hover,
                        q.h - 12.0f, m_theme.focus, 1.0f);
    }

    if (flash > 0.005f) {
        Color sheen = m_theme.text;
        sheen.a = flash * 0.11f;
        FillRoundedRect(m_canvas, q.x + 2.0f, q.y + 2.0f,
                        q.w - 4.0f, (q.h - 4.0f) * 0.48f, sheen, 4.0f);
    }
    (void)press;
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
    hovered = m_enabled && !m_inputBlocked && visible &&
              Contains(out.x, out.y, out.w, out.h, m_input.MouseX(), m_input.MouseY());
    const int index = m_widgetIndex++;
    if (hovered) m_focus = index;
    const bool focused = m_enabled && m_focus == index;
    const bool mouseDown = hovered && m_input.IsMouseDown((int)MouseButton::Left);
    StepAnim(index, visible, hovered, focused, mouseDown);
    m_lastHovered = hovered;
    m_lastFocused = focused;
    if (visible) {
        DrawItemBackground(out, focused, hovered, index);
        const RectF labelRect = AnimatedRect(out, index);
        DrawItemLabel(labelRect, label, m_enabled ? baseColor : m_theme.disabled, align);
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
    if (!m_enabled || m_inputBlocked) return false;
    const bool accept = (m_focus == index) && m_nav.accept;
    const bool click = hovered && m_input.MousePressed((int)MouseButton::Left);
    const bool activated = accept || click;
    if (activated) {
        WidgetAnim& a = Anim(index);
        a.flash = 1.0f;
        a.press = (std::max)(a.press, 0.92f);
    }
    return activated;
}

bool Ui::AxisStep(int index, float& delta) const {
    if (!m_enabled || m_inputBlocked || m_focus != index) return false;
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
    if (m_enabled && !m_inputBlocked && m_focus == index && !activated && m_lastWidgetCount > 1) {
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

bool Ui::KeyBinding(const char* label, const char* binding) {
    RectF r;
    bool hovered = false;
    const int index = m_widgetIndex;
    Item("", r, hovered, m_theme.text);
    const WidgetAnim& a = Anim(index);
    const RectF q = AnimatedRect(r, index);
    const float pressShift = a.press * 1.05f;
    const float textY = q.y + (q.h - TextHeight()) * 0.5f + pressShift;

    char order[8];
    std::snprintf(order, sizeof(order), "%02d", index + 1);
    const float orderX = q.x + m_theme.padding;
    DrawText(order, orderX, textY,
             m_enabled ? MixColor(m_theme.textDim, m_theme.focus, a.focus)
                       : m_theme.disabled);
    const float sepX = orderX + TextWidth("00") + 10.0f;
    Color separator = MixColor(m_theme.itemBorder, m_theme.focus, a.focus * 0.75f);
    separator.a = 0.72f;
    m_canvas.Rect(sepX, q.y + q.h * 0.24f, 1.0f, q.h * 0.52f, separator);
    DrawText(label ? label : "", sepX + 12.0f, textY,
             m_enabled ? m_theme.text : m_theme.disabled);

    const float capW = (std::max)(118.0f, (std::min)(178.0f, q.w * 0.34f));
    const float capH = (std::min)(q.h - 10.0f, 28.0f);
    const float capX = q.x + q.w - m_theme.padding - capW;
    const float capY = q.y + (q.h - capH) * 0.5f - a.hover * 0.7f + a.press * 1.45f;
    const float emphasis = (std::max)(a.focus, (std::max)(a.hover * 0.64f, a.flash * 0.85f));

    Color capEdge = MixColor(m_theme.itemBorder, m_theme.focus, emphasis);
    capEdge.a = 0.80f + 0.20f * emphasis;
    Color capFill = MixColor(kControlFill, m_theme.accent, a.focus * 0.18f + a.hover * 0.075f);
    capFill = MixColor(capFill, m_theme.text, a.flash * 0.10f);
    FillRoundedRect(m_canvas, capX + 1.5f, capY + 3.0f, capW, capH,
                    Alpha(m_theme.shadow, 0.62f), 7.0f);
    FillRoundedRect(m_canvas, capX, capY, capW, capH, capEdge, 7.0f);
    FillRoundedRect(m_canvas, capX + 1.0f, capY + 1.0f, capW - 2.0f, capH - 2.0f,
                    capFill, 6.0f);
    Color capSheen = m_theme.text;
    capSheen.a = 0.07f + a.hover * 0.035f + a.focus * 0.055f;
    m_canvas.Rect(capX + 7.0f, capY + 2.0f, capW - 14.0f, 1.0f, capSheen);

    const char* keyText = (binding && *binding) ? binding : "NONE";
    const float keyW = TextWidth(keyText);
    const float keyY = capY + (capH - TextHeight()) * 0.5f;
    DrawText(keyText, capX + (capW - keyW) * 0.5f, keyY,
             m_enabled ? MixColor(m_theme.accent, m_theme.focus, (std::max)(a.focus, a.flash))
                       : m_theme.disabled);
    const float chevronAlpha = (std::max)(a.focus, a.hover * 0.68f);
    if (chevronAlpha > 0.02f) {
        DrawText(">", capX + 11.0f, keyY, Alpha(m_theme.focus, chevronAlpha));
        const float lw = TextWidth("<");
        DrawText("<", capX + capW - 11.0f - lw, keyY, Alpha(m_theme.focus, chevronAlpha));
    }

    const bool activated = Activated(index, hovered);
    AdvanceItem();
    return activated;
}

bool Ui::MenuItem(const char* label, bool selected) {
    RectF r;
    bool hovered = false;
    const int index = m_widgetIndex;
    Item(label, r, hovered, selected ? m_theme.focus : m_theme.text);
    if (selected) {
        const RectF q = AnimatedRect(r, index);
        m_canvas.Rect(q.x + m_theme.padding, q.y + q.h - kSelectedUnderlineOffset,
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
    WidgetAnim& anim = Anim(index);
    const RectF q = AnimatedRect(r, index);
    const bool wasHovered = hovered;

    bool changed = false;
    if (Activated(index, hovered)) {
        value = !value;
        changed = true;
    }
    if (!anim.valueSeeded) {
        anim.value = value ? 1.0f : 0.0f;
        anim.valueSeeded = true;
    }
    anim.value = Approach(anim.value, value ? 1.0f : 0.0f, 22.0f, m_frameDt);
    const float checkT = Clamp01(anim.value);

    const float box = q.h - kControlVerticalInset;
    const float bx = q.x + q.w - m_theme.padding - box;
    const float by = q.y + (q.h - box) * 0.5f;
    Color edge = MixColor(m_theme.panelBorder, m_theme.focus,
                          (std::max)(anim.hover * 0.65f, anim.focus));
    FillRoundedRect(m_canvas, bx, by, box, box, edge, 4.0f);
    FillRoundedRect(m_canvas, bx + kCheckboxBorderThickness, by + kCheckboxBorderThickness,
                    box - kCheckboxBorderThickness * 2.0f,
                    box - kCheckboxBorderThickness * 2.0f, kControlFill, 3.0f);
    if (checkT > 0.002f) {
        const float fillSize = (box - kCheckboxFillInset * 2.0f) * checkT;
        const float fx = bx + (box - fillSize) * 0.5f;
        const float fy = by + (box - fillSize) * 0.5f;
        FillRoundedRect(m_canvas, fx, fy, fillSize, fillSize,
                        MixColor(m_theme.accent, m_theme.focus, checkT), 3.0f);
    }
    (void)wasHovered;
    AdvanceItem();
    return changed;
}

bool Ui::SliderFloat(const char* label, float& value, float minValue, float maxValue,
                     float step, const char* format) {
    RectF r;
    bool hovered = false;
    // The track lives at the bottom of the row, so the label is top-aligned.
    r = NextItemRect();
    const bool visible = IsVisible(r);
    hovered = m_enabled && !m_inputBlocked && visible &&
              Contains(r.x, r.y, r.w, r.h, m_input.MouseX(), m_input.MouseY());
    const int widget = m_widgetIndex++;
    if (hovered) m_focus = widget;
    const bool focused = m_enabled && m_focus == widget;
    const bool mouseDown = hovered && m_input.IsMouseDown((int)MouseButton::Left);
    StepAnim(widget, visible, hovered, focused, mouseDown);
    m_lastHovered = hovered;
    m_lastFocused = focused;
    if (visible) DrawItemBackground(r, focused, hovered, widget);

    const float range = maxValue - minValue;
    bool changed = false;
    float delta = 0.0f;
    if (AxisStep(widget, delta) && range > 0.0f) {
        const float stepSize = step > 0.0f ? step : range * kSliderStepFraction;
        value += delta * stepSize;
        changed = true;
    }

    const RectF q = AnimatedRect(r, widget);
    const float trackX = q.x + m_theme.padding;
    const float trackW = q.w - m_theme.padding * 2.0f;
    const float trackY = q.y + q.h - kSliderTrackBottomOffset;
    if (hovered && !m_inputBlocked && m_input.IsMouseDown((int)MouseButton::Left) &&
        trackW > 0.0f && range > 0.0f) {
        const float t = Clamp01(((float)m_input.MouseX() - trackX) / trackW);
        float raw = minValue + t * range;
        if (step > 0.0f) raw = minValue + std::round((raw - minValue) / step) * step;
        value = raw;
        changed = true;
    }
    value = (std::max)(minValue, (std::min)(value, maxValue));

    const float targetT = range > 0.0f ? Clamp01((value - minValue) / range) : 0.0f;
    WidgetAnim& anim = Anim(widget);
    if (!anim.valueSeeded) {
        anim.value = targetT;
        anim.valueSeeded = true;
    }
    anim.value = Approach(anim.value, targetT, changed ? 30.0f : 20.0f, m_frameDt);
    const float t = anim.value;

    if (visible) {
        DrawText(label, q.x + m_theme.padding, q.y + kSliderLabelOffsetY,
                 m_enabled ? m_theme.text : m_theme.disabled);
        FillRoundedRect(m_canvas, trackX, trackY, trackW, kSliderTrackHeight,
                        kControlFill, kSliderTrackHeight * 0.5f);
        FillRoundedRect(m_canvas, trackX, trackY, (std::max)(kSliderTrackHeight, trackW * t),
                        kSliderTrackHeight,
                        MixColor(m_theme.accent, m_theme.focus, anim.focus * 0.45f),
                        kSliderTrackHeight * 0.5f);
        const float knobW = kSliderKnobWidth + anim.hover * 2.2f + anim.focus * 1.3f;
        const float knobH = kSliderKnobHeight + anim.hover * 3.0f + anim.press * 1.2f;
        const float knobX = trackX + trackW * t - knobW * 0.5f;
        const float knobY = trackY + kSliderTrackHeight * 0.5f - knobH * 0.5f;
        FillRoundedRect(m_canvas, knobX + 1.0f, knobY + 2.0f, knobW, knobH,
                        Alpha(m_theme.shadow, 0.55f), knobW * 0.5f);
        FillRoundedRect(m_canvas, knobX, knobY, knobW, knobH, m_theme.focus,
                        knobW * 0.5f);
        const float innerW = (std::max)(2.0f, knobW - 4.0f);
        FillRoundedRect(m_canvas, knobX + 2.0f, knobY + 2.0f, innerW,
                        (std::max)(2.0f, knobH - 4.0f),
                        MixColor(m_theme.focus, m_theme.text, anim.hover * 0.45f),
                        innerW * 0.5f);

        char buf[kSliderValueBufferSize];
        const char* valueFormat = format ? format : kSliderValueFormat;
        std::snprintf(buf, sizeof(buf), valueFormat, value);
        DrawText(buf, q.x + q.w - m_theme.padding - TextWidth(buf), q.y + kSliderLabelOffsetY,
                 changed ? m_theme.focus
                         : MixColor(m_theme.textDim, m_theme.text, anim.focus * 0.75f));
    }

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

    const RectF q = AnimatedRect(r, widget);
    const WidgetAnim& anim = Anim(widget);
    const char* value = options[index];
    const float valueWidth = TextWidth(value);
    const float valueX = q.x + q.w - m_theme.padding - valueWidth;
    const float textY = q.y + (q.h - TextHeight()) * 0.5f;
    DrawText(value, valueX, textY,
             !m_enabled ? m_theme.disabled
                        : MixColor(m_theme.accent, m_theme.focus,
                                   (std::max)(anim.focus * 0.55f, anim.flash)));
    if (anim.focus > 0.03f) {
        DrawText("<", valueX - TextWidth("<") - kOptionArrowGap, textY,
                 Alpha(m_theme.focus, anim.focus * 0.86f));
        DrawText(">", valueX + valueWidth + kOptionArrowGap, textY,
                 Alpha(m_theme.focus, anim.focus * 0.86f));
    }

    AdvanceItem();
    return changed;
}

bool Ui::SliderInt(const char* label, int& value, int minValue, int maxValue) {
    float f = (float)value;
    const bool changed = SliderFloat(label, f, (float)minValue, (float)maxValue, 1.0f, "%.0f");
    value = (int)(f + (f >= 0.0f ? 0.5f : -0.5f));
    value = (std::max)(minValue, (std::min)(value, maxValue));
    return changed;
}

bool Ui::Toggle(const char* label, bool& value) {
    RectF r;
    bool hovered = false;
    const int index = m_widgetIndex;
    Item(label, r, hovered, m_theme.text);
    bool changed = false;
    if (Activated(index, hovered)) {
        value = !value;
        changed = true;
    }
    WidgetAnim& anim = Anim(index);
    if (!anim.valueSeeded) {
        anim.value = value ? 1.0f : 0.0f;
        anim.valueSeeded = true;
    }
    anim.value = Approach(anim.value, value ? 1.0f : 0.0f, 20.0f, m_frameDt);
    const float t = Clamp01(anim.value);
    const RectF q = AnimatedRect(r, index);

    const float pillW = kTogglePillWidth;
    const float pillH = kTogglePillHeight;
    const float px = q.x + q.w - m_theme.padding - pillW;
    const float py = q.y + (q.h - pillH) * 0.5f;
    FillRoundedRect(m_canvas, px, py, pillW, pillH,
                    MixColor(kToggleOffFill, m_theme.accent, t), pillH * 0.5f);
    const float knob = pillH - kTogglePadding * 2.0f;
    const float travel = pillW - knob - kTogglePadding * 2.0f;
    const float kx = px + kTogglePadding + travel * t;
    const float ky = py + kTogglePadding;
    FillRoundedRect(m_canvas, kx, ky, knob, knob,
                    MixColor(m_theme.textDim, m_theme.focus, t), knob * 0.5f);
    AdvanceItem();
    return changed;
}

bool Ui::TextInput(const char* id, std::string& text) {
    RectF r;
    bool hovered = false;
    const int index = m_widgetIndex;
    Item(id, r, hovered, m_theme.text);

    const bool focused = m_enabled && !m_inputBlocked && m_focus == index;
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

    const RectF q = AnimatedRect(r, index);
    const float textW = TextWidth(text.c_str());
    DrawText(text.c_str(), q.x + q.w - m_theme.padding - textW,
             q.y + (q.h - TextHeight()) * 0.5f, m_theme.accent);
    if (focused) {
        m_canvas.Rect(q.x + q.w - m_theme.padding + kTextInputCaretOffsetX,
                      q.y + kTextInputCaretInsetY, kTextInputCaretWidth,
                      q.h - kTextInputCaretInsetY * 2.0f, m_theme.focus);
    }
    AdvanceItem();
    return changed;
}

bool Ui::Tabs(const char* const* labels, int count, int& active) {
    if (!labels || count <= 0) return false;
    active = (std::max)(0, (std::min)(active, count - 1));

    RectF r = NextItemRect();
    const bool visible = IsVisible(r);
    const bool hovered = m_enabled && !m_inputBlocked && visible &&
        Contains(r.x, r.y, r.w, r.h, m_input.MouseX(), m_input.MouseY());
    const int widget = m_widgetIndex++;
    if (hovered) m_focus = widget;
    const bool focused = m_enabled && m_focus == widget;
    StepAnim(widget, visible, hovered, focused,
             hovered && m_input.IsMouseDown((int)MouseButton::Left));
    m_lastHovered = hovered;
    m_lastFocused = focused;

    bool changed = false;
    const float cell = r.w / (float)count;
    if (hovered && !m_inputBlocked && m_input.MousePressed((int)MouseButton::Left)) {
        active = (std::max)(0, (std::min)((int)(((float)m_input.MouseX() - r.x) / cell), count - 1));
        changed = true;
    }
    if (focused && !m_inputBlocked) {
        if (m_nav.left) { active = (active + count - 1) % count; changed = true; }
        else if (m_nav.right || m_nav.accept) { active = (active + 1) % count; changed = true; }
    }

    WidgetAnim& anim = Anim(widget);
    if (!anim.valueSeeded) {
        anim.value = (float)active;
        anim.valueSeeded = true;
    }
    anim.value = Approach(anim.value, (float)active, 18.0f, m_frameDt);
    const float slide = anim.value;

    if (visible) {
        const RectF q = AnimatedRect(r, widget);
        const float qCell = (q.w - 6.0f) / (float)count;
        FillRoundedRect(m_canvas, q.x, q.y, q.w, q.h,
                        MixColor(kTabFill, m_theme.itemFill, anim.hover * 0.35f), 7.0f);
        Color baseEdge = MixColor(m_theme.itemBorder, m_theme.focus,
                                  (std::max)(anim.hover * 0.45f, anim.focus * 0.70f));
        baseEdge.a = 0.70f;
        // Top and bottom hairlines keep the segmented control crisp over paper.
        m_canvas.Rect(q.x + 6.0f, q.y + 1.0f, q.w - 12.0f, 1.0f, baseEdge);
        m_canvas.Rect(q.x + 6.0f, q.y + q.h - 2.0f, q.w - 12.0f, 1.0f, baseEdge);

        const float indicatorX = q.x + 3.0f + qCell * slide;
        Color indicator = MixColor(m_theme.accent, m_theme.focus, anim.focus * 0.24f);
        indicator.a = 0.96f;
        FillRoundedRect(m_canvas, indicatorX, q.y + 3.0f, qCell, q.h - 6.0f,
                        indicator, 5.0f);
        Color indicatorTop = m_theme.text;
        indicatorTop.a = 0.10f + anim.focus * 0.06f;
        m_canvas.Rect(indicatorX + 6.0f, q.y + 4.0f, qCell - 12.0f, 1.0f, indicatorTop);
        if (anim.focus > 0.02f) {
            FillRoundedRect(m_canvas, indicatorX + 8.0f, q.y + q.h - 5.0f,
                            qCell - 16.0f, kTabUnderlineHeight,
                            Alpha(m_theme.focus, anim.focus), 1.5f);
        }

        const float labelY = q.y + (q.h - TextHeight()) * 0.5f + anim.press * 0.8f;
        for (int i = 0; i < count; ++i) {
            const float cx = q.x + 3.0f + qCell * (float)i;
            const float proximity = Clamp01(1.0f - std::fabs(slide - (float)i));
            const Color labelColor = MixColor(m_theme.textDim, m_theme.text, proximity);
            const float tw = TextWidth(labels[i]);
            DrawText(labels[i], cx + (qCell - tw) * 0.5f, labelY,
                     m_enabled ? labelColor : m_theme.disabled);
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

