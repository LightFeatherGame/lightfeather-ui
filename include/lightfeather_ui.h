#pragma once
#include "lightfeather_input.h"
#include "lightfeather_renderer.h"
#include <algorithm>
#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

// ------------------------------------------------------------
// LightFeather UI v1.0.0 - immediate-mode UI for LightFeather Engine.
//
// Rendering goes through a small Canvas interface (rectangles + textured
// quads), so widgets work over the DX11 renderer (RendererCanvas) or a mock.
// Text uses DirectWrite (the DirectX text stack): glyphs are mapped, measured
// and rasterized by DirectWrite into an alpha coverage atlas, uploaded to a
// D3D11 texture and drawn as batched DX11 quads. No GDI is involved.
//
// Navigation is provided by the host every frame (NavState), keeping the
// library independent from game action ids. Mouse input comes from
// lightfeather-input.
// ------------------------------------------------------------
namespace lightfeather {
namespace ui {

inline constexpr const char* kVersion = "1.0.0";

// ------------------------------------------------------------
// Shared font and theme defaults
// ------------------------------------------------------------
constexpr int kDefaultFontPixelHeight = 18;
constexpr float kDefaultFontStrokeWidth = 0.14f;
constexpr int kFontAtlasSize = 1024;
constexpr int kFontAtlasPadding = 1;
constexpr int kFontAsciiGlyphCount = 128;
constexpr int kFontQuadBatchSize = 64;
constexpr int kQuadFloatCount = 8; // x, y, w, h, u0, v0, u1, v1

constexpr Color kDefaultPanel       { 0.06f, 0.07f, 0.12f, 0.92f };
constexpr Color kDefaultPanelBorder { 0.20f, 0.35f, 0.55f, 1.00f };
constexpr Color kDefaultText        { 0.88f, 0.92f, 1.00f, 1.00f };
constexpr Color kDefaultTextDim     { 0.50f, 0.56f, 0.66f, 1.00f };
constexpr Color kDefaultAccent      { 0.25f, 0.60f, 0.95f, 1.00f };
constexpr Color kDefaultFocus       { 0.30f, 0.85f, 1.00f, 1.00f };
constexpr Color kDefaultDisabled    { 0.30f, 0.32f, 0.38f, 1.00f };
constexpr Color kDefaultItemFill    { 0.07f, 0.09f, 0.14f, 0.85f };
constexpr Color kDefaultItemBorder  { 0.16f, 0.24f, 0.36f, 0.90f };
constexpr Color kDefaultGlow        { 0.30f, 0.85f, 1.00f, 0.25f };
constexpr Color kDefaultShadow      { 0.00f, 0.00f, 0.00f, 0.50f };
constexpr float kDefaultPadding = 14.0f;
constexpr float kDefaultSpacing = 8.0f;
constexpr float kDefaultItemHeight = 34.0f;
constexpr float kDefaultPulseSpeed = 5.0f;

constexpr float kUseThemeSpacing = -1.0f; // sentinel for Spacing(height)
constexpr int kNoTextFocus = -1;          // sentinel when no TextInput owns typed text

// One textured quad; text is drawn as a batch of these.
struct TexturedQuad {
    float x, y, w, h;
    float u0, v0, u1, v1;
};

class Canvas {
public:
    using TextureHandle = uintptr_t;
    static constexpr TextureHandle InvalidTexture = 0;

    virtual ~Canvas() = default;
    virtual void Rect(float x, float y, float w, float h, const Color& color) = 0;
    // RGBA8 texture; returns a handle owned by the canvas implementation.
    virtual TextureHandle CreateTexture(const uint8_t* rgba, int width, int height) = 0;
    virtual void UpdateTexture(TextureHandle texture, const uint8_t* rgba,
                               int x, int y, int w, int h) = 0;
    virtual void TexturedRect(float x, float y, float w, float h,
                              float u0, float v0, float u1, float v1,
                              const Color& tint, TextureHandle texture) = 0;
    // Batched form: one virtual call per run of quads sharing texture and tint.
    // Backends should override this to append all vertices at once.
    virtual void TexturedRects(const TexturedQuad* quads, int count,
                               const Color& tint, TextureHandle texture) {
        for (int i = 0; i < count; ++i) {
            const TexturedQuad& q = quads[i];
            TexturedRect(q.x, q.y, q.w, q.h, q.u0, q.v0, q.u1, q.v1, tint, texture);
        }
    }
    // Optional scissor clipping; backends without it can ignore these.
    virtual void PushClip(float x, float y, float w, float h) {
        (void)x; (void)y; (void)w; (void)h;
    }
    virtual void PopClip() {}

    virtual int Width() const = 0;
    virtual int Height() const = 0;
};

// Canvas backed by lightfeather::Renderer.
class RendererCanvas : public Canvas {
public:
    explicit RendererCanvas(Renderer& renderer) : m_renderer(renderer) {}
    void Rect(float x, float y, float w, float h, const Color& color) override {
        m_renderer.DrawRect(x, y, w, h, color);
    }
    TextureHandle CreateTexture(const uint8_t* rgba, int width, int height) override {
        return (TextureHandle)m_renderer.CreateTexture(rgba, width, height);
    }
    void UpdateTexture(TextureHandle texture, const uint8_t* rgba,
                       int x, int y, int w, int h) override {
        m_renderer.UpdateTexture((Renderer::TextureId)texture, rgba, x, y, w, h);
    }
    void TexturedRect(float x, float y, float w, float h,
                      float u0, float v0, float u1, float v1,
                      const Color& tint, TextureHandle texture) override {
        m_renderer.DrawTexturedRect(x, y, w, h, u0, v0, u1, v1, tint,
                                    (Renderer::TextureId)texture);
    }
    void TexturedRects(const TexturedQuad* quads, int count,
                       const Color& tint, TextureHandle texture) override {
        // Fixed stack chunk: no allocation, one renderer call per batch.
        float buffer[kQuadFloatCount * kFontQuadBatchSize];
        int filled = 0;
        for (int i = 0; i < count; ++i) {
            const TexturedQuad& q = quads[i];
            float* dst = buffer + filled * kQuadFloatCount;
            dst[0] = q.x; dst[1] = q.y; dst[2] = q.w; dst[3] = q.h;
            dst[4] = q.u0; dst[5] = q.v0; dst[6] = q.u1; dst[7] = q.v1;
            if (++filled == kFontQuadBatchSize) {
                m_renderer.DrawTexturedRects(buffer, filled, tint, (Renderer::TextureId)texture);
                filled = 0;
            }
        }
        if (filled > 0) {
            m_renderer.DrawTexturedRects(buffer, filled, tint, (Renderer::TextureId)texture);
        }
    }
    void PushClip(float x, float y, float w, float h) override {
        m_renderer.PushClipRect(x, y, w, h);
    }
    void PopClip() override { m_renderer.PopClipRect(); }
    int Width() const override { return m_renderer.Width(); }
    int Height() const override { return m_renderer.Height(); }

private:
    Renderer& m_renderer;
};

// LightFeather UI font backed by DirectWrite glyph rasterization into a DX11 atlas.
class Font {
public:
    explicit Font(int pixelHeight = kDefaultFontPixelHeight,
                  float strokeWidth = kDefaultFontStrokeWidth,
                  bool serifDisplay = false);
    ~Font();
    Font(const Font&) = delete;
    Font& operator=(const Font&) = delete;

    bool IsReady() const { return m_pixelHeight > 0; }
    int PixelHeight() const { return m_pixelHeight; }
    int LineHeight() const { return m_lineHeight; }
    int Ascent() const { return m_ascent; }

    float Measure(const char* utf8) const;
    void Draw(Canvas& canvas, const char* utf8, float x, float y, const Color& color);

private:
    struct Glyph {
        float u0 = 0, v0 = 0, u1 = 0, v1 = 0;
        float w = 0, h = 0;
        float advance = 0;
        float offX = 0, offY = 0; // quad offset from pen position
        bool valid = false;
    };

    const Glyph& GetGlyph(Canvas& canvas, uint32_t codepoint);
    bool Rasterize(Canvas& canvas, uint32_t codepoint, Glyph& out);

    int m_pixelHeight = kDefaultFontPixelHeight;
    int m_lineHeight = 0;
    int m_ascent = 0;
    std::vector<uint8_t> m_atlas;
    int m_atlasWidth = kFontAtlasSize;
    int m_atlasHeight = kFontAtlasSize;
    bool m_serifDisplay = false;
    int m_penX = kFontAtlasPadding;
    int m_penY = kFontAtlasPadding;
    int m_rowHeight = 0;
    Canvas::TextureHandle m_texture = Canvas::InvalidTexture;
    std::unordered_map<uint32_t, Glyph> m_glyphs;
    const Glyph* m_asciiGlyphs[kFontAsciiGlyphCount] = {}; // fast path for ASCII
    mutable float m_asciiAdvance[kFontAsciiGlyphCount] = {};
    mutable bool m_asciiAdvanceKnown[kFontAsciiGlyphCount] = {};
};

enum class Align { Left, Center, Right };

struct Theme {
    Color panel       = kDefaultPanel;
    Color panelBorder = kDefaultPanelBorder;
    Color text        = kDefaultText;
    Color textDim     = kDefaultTextDim;
    Color accent      = kDefaultAccent;
    Color focus       = kDefaultFocus;
    Color disabled    = kDefaultDisabled;
    // Game chrome
    Color itemFill    = kDefaultItemFill;
    Color itemBorder  = kDefaultItemBorder;
    Color glow        = kDefaultGlow;
    Color shadow      = kDefaultShadow;
    float padding     = kDefaultPadding;
    float spacing     = kDefaultSpacing;
    float itemHeight  = kDefaultItemHeight;
    int fontHeight    = kDefaultFontPixelHeight;
    float pulseSpeed  = kDefaultPulseSpeed;
};

// Filled by the host from its own key/gamepad bindings.
struct NavState {
    bool up = false;
    bool down = false;
    bool left = false;
    bool right = false;
    bool accept = false;
    bool cancel = false;
};

class Ui {
public:
    Ui(Input& input, Canvas& canvas, const Theme& theme = Theme{});
    Ui(const Ui&) = delete;
    Ui& operator=(const Ui&) = delete;

    void BeginFrame(const NavState& nav = NavState{});
    void EndFrame();

    // --- Layout ---
    void BeginColumn(float x, float y, float width);
    // Splits the next row into `cells` equal widgets (e.g. two buttons).
    void BeginRow(float x, float y, float width, int cells);
    void Spacing(float height = kUseThemeSpacing);

    // --- Non-interactive ---
    void Label(const char* text, Align align = Align::Left);
    void LabelDim(const char* text, Align align = Align::Left);
    void Separator();
    void Panel(float x, float y, float w, float h);
    void ProgressBar(const char* label, float value01);

    // --- Interactive (return true when activated/changed this frame) ---
    bool Button(const char* label, Align align = Align::Left);
    // Animated action-to-keycard row for binding pages.
    bool KeyBinding(const char* label, const char* binding);
    bool Checkbox(const char* label, bool& value);
    bool SliderFloat(const char* label, float& value, float minValue, float maxValue,
                     float step = 0.0f, const char* format = nullptr);
    bool SliderInt(const char* label, int& value, int minValue, int maxValue);
    bool MenuItem(const char* label, bool selected = false);
    // Cyclic choice: left/right or accept changes `index` within `count` options.
    bool Option(const char* label, int& index, const char* const* options, int count);
    // Switch-style on/off control.
    bool Toggle(const char* label, bool& value);
    // Editable UTF-8 text field (captures lightfeather-input's text buffer while focused).
    bool TextInput(const char* id, std::string& text);
    // Segmented tab bar: left/right (or accept) changes `active`.
    bool Tabs(const char* const* labels, int count, int& active);
    // Header opening an inline option list below it.
    bool Dropdown(const char* label, int& index, const char* const* options, int count);

    // --- Overlays ---
    // Dims the screen, draws a centered panel and starts a column inside it.
    void BeginModal(float width, float height);
    void EndModal();
    // Small hint near the mouse, only when the last submitted item was hovered.
    void Tooltip(const char* text);

    // --- Clipping / scrolling ---
    void PushClip(float x, float y, float w, float h);
    void PopClip();
    // Clips to the viewport and offsets the layout by the stored scroll value.
    // Wheel scrolls when the mouse is inside; the focused item auto-scrolls.
    bool BeginScroll(const char* id, float height);
    void EndScroll();
    float ScrollOffset(const char* id) const;
    void ResetScroll(const char* id);

    // --- Text helpers ---
    float TextWidth(const char* text) const;
    float TextHeight() const;
    void DrawText(const char* text, float x, float y, const Color& color);

    int FocusedIndex() const { return m_focus; }
    void SetFocus(int index) { m_focus = index; }
    // Seconds used for pulsing/animations; the host advances it each frame.
    void SetTime(float seconds) { m_time = seconds; }
    float Time() const { return m_time; }
    // Disabled widgets are dimmed and never activate or take focus.
    void SetEnabled(bool enabled) { m_enabled = enabled; }
    bool IsEnabled() const { return m_enabled; }
    // Blocks activation and navigation while leaving widgets fully rendered.
    // Used to keep the outgoing screen visible during a transition.
    void SetInputBlocked(bool blocked) { m_inputBlocked = blocked; }
    bool IsInputBlocked() const { return m_inputBlocked; }
    void ResetAnimations();
    // Runtime layout overrides.
    void SetItemHeight(float height) { m_theme.itemHeight = height; }
    void SetSpacing(float spacing) { m_theme.spacing = spacing; }
    void SetPadding(float padding) { m_theme.padding = padding; }
    void Indent(float pixels) { m_indent += pixels; }
    void Unindent(float pixels) {
        m_indent = (std::max)(0.0f, m_indent - (pixels < 0.0f ? m_indent : pixels));
    }
    // State of the most recently submitted item (for custom widgets).
    bool IsItemHovered() const { return m_lastHovered; }
    bool IsItemFocused() const { return m_lastFocused; }
    const Theme& GetTheme() const { return m_theme; }
    Font& GetFont() { return m_font; }

private:
    struct RectF { float x, y, w, h; };

    RectF NextItemRect();
    void AdvanceItem();
    struct WidgetAnim {
        float hover = 0.0f;
        float focus = 0.0f;
        float press = 0.0f;
        float flash = 0.0f;
        float value = 0.0f;
        bool valueSeeded = false;
    };

    WidgetAnim& Anim(int index);
    const WidgetAnim& Anim(int index) const;
    void StepAnim(int index, bool visible, bool hovered, bool focused, bool mouseDown);
    RectF AnimatedRect(const RectF& rect, int animIndex) const;
    bool Item(const char* label, RectF& out, bool& hovered, const Color& baseColor,
              Align align = Align::Left);
    bool Activated(int index, bool hovered);
    void DrawItemBackground(const RectF& rect, bool focused, bool hovered, int animIndex = -1);
    void DrawItemLabel(const RectF& rect, const char* label, const Color& color,
                       Align align = Align::Left);
    bool AxisStep(int index, float& delta) const;
    bool IsVisible(const RectF& rect) const;

    struct ClipRect { float x, y, w, h; };
    struct ScrollView { std::string id; float startY, height, offset, nudge; };

    Input& m_input;
    Canvas& m_canvas;
    Theme m_theme;
    Font m_font;
    NavState m_nav;

    float m_cursorX = 0.0f;
    float m_cursorY = 0.0f;
    float m_columnWidth = 0.0f;
    bool m_usingRow = false;
    float m_rowStartX = 0.0f;
    float m_rowCellWidth = 0.0f;
    int m_rowCells = 1;
    int m_rowCellsLeft = 1;

    int m_widgetIndex = 0;
    int m_lastWidgetCount = 0;
    int m_focus = 0;
    bool m_enabled = true;
    float m_time = 0.0f;
    float m_lastTime = 0.0f;
    float m_frameDt = 0.016f;
    float m_indent = 0.0f;
    bool m_inputBlocked = false;
    std::vector<WidgetAnim> m_anims;
    bool m_lastHovered = false;
    bool m_lastFocused = false;
    std::vector<ClipRect> m_clips;
    std::vector<ScrollView> m_scrollStack;
    std::unordered_map<std::string, float> m_scrollOffsets;
    int m_textFocus = kNoTextFocus;
    std::string m_openDropdown;
};

} // namespace ui
} // namespace lightfeather
