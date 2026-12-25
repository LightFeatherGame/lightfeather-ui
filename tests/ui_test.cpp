#include "lightfeather_ui.h"
#include <array>
#include <cassert>
#include <iostream>
#include <vector>

using namespace lightfeather;
using namespace lightfeather::ui;

struct MockCanvas : Canvas {
    std::vector<std::array<float, 4>> rects;
    int textures = 0;
    int updates = 0;
    int textured = 0;
    int batches = 0;
    int clips = 0;
    int unclips = 0;

    void Rect(float x, float y, float w, float h, const Color&) override {
        rects.push_back({ x, y, w, h });
    }
    TextureHandle CreateTexture(const uint8_t*, int, int) override {
        return (TextureHandle)++textures;
    }
    void UpdateTexture(TextureHandle, const uint8_t*, int, int, int, int) override {
        ++updates;
    }
    void TexturedRect(float x, float y, float w, float h,
                      float, float, float, float,
                      const Color&, TextureHandle) override {
        ++textured;
        rects.push_back({ x, y, w, h });
    }
    void TexturedRects(const TexturedQuad* quads, int count,
                       const Color& tint, TextureHandle texture) override {
        ++batches;
        for (int i = 0; i < count; ++i) {
            const TexturedQuad& q = quads[i];
            TexturedRect(q.x, q.y, q.w, q.h, q.u0, q.v0, q.u1, q.v1, tint, texture);
        }
    }
    void PushClip(float, float, float, float) override { ++clips; }
    void PopClip() override { ++unclips; }
    int Width() const override { return 960; }
    int Height() const override { return 720; }
};

int main() {
    Input input;
    MockCanvas canvas;
    Ui ui(input, canvas);
    const auto frame = [&ui](NavState nav = NavState{}) {
        ui.BeginColumn(100.0f, 100.0f, 400.0f); // layout restarts every frame
        ui.BeginFrame(nav);
    };

    // Frame 1: focus starts at 0, nothing accepted.
    input.BeginFrame();
    frame();
    assert(!ui.Button("ONE"));
    assert(!ui.Button("TWO"));
    assert(!ui.Button("THREE"));
    ui.EndFrame();

    // Down moves focus to the second item...
    input.BeginFrame();
    NavState down;
    down.down = true;
    frame(down);
    assert(!ui.Button("ONE"));
    assert(!ui.Button("TWO"));
    assert(!ui.Button("THREE"));
    ui.EndFrame();
    assert(ui.FocusedIndex() == 1);

    // ...and accept then activates only it.
    input.BeginFrame();
    NavState accept;
    accept.accept = true;
    frame(accept);
    assert(!ui.Button("ONE"));
    assert(ui.Button("TWO"));
    assert(!ui.Button("THREE"));
    ui.EndFrame();

    // Checkbox toggles with accept.
    bool checked = false;
    input.BeginFrame();
    ui.SetFocus(0);
    frame(accept);
    assert(ui.Checkbox("CHECK", checked));
    ui.EndFrame();
    assert(checked);

    // Mouse click activates the item under the cursor.
    input.BeginFrame();
    input.OnMouseMove(110, 110);
    input.OnMouseDown((int)MouseButton::Left);
    frame();
    assert(ui.Button("CLICK"));
    ui.EndFrame();
    input.OnMouseUp((int)MouseButton::Left);
    input.OnMouseMove(0, 0);

    // Focused slider changes with right.
    float volume = 0.5f;
    input.BeginFrame();
    ui.SetFocus(0);
    NavState right;
    right.right = true;
    frame(right);
    assert(ui.SliderFloat("VOL", volume, 0.0f, 1.0f));
    ui.EndFrame();
    assert(volume > 0.5f && volume <= 1.0f);

    // Slider clamps out-of-range values.
    float clamped = 5.0f;
    input.BeginFrame();
    frame();
    ui.SliderFloat("CLAMP", clamped, 0.0f, 1.0f);
    ui.EndFrame();
    assert(clamped == 1.0f);

    // Option cycles with right / accept.
    const char* options[] = { "OFF", "ON" };
    int optionIndex = 0;
    input.BeginFrame();
    ui.SetFocus(0);
    frame(right);
    assert(ui.Option("TOGGLE", optionIndex, options, 2));
    ui.EndFrame();
    assert(optionIndex == 1);
    input.BeginFrame();
    ui.SetFocus(0);
    frame(accept);
    assert(ui.Option("TOGGLE", optionIndex, options, 2));
    ui.EndFrame();
    assert(optionIndex == 0);

    // Row layout keeps widgets on one line, then wraps.
    MockCanvas rowCanvas;
    Ui rowUi(input, rowCanvas);
    input.BeginFrame();
    rowUi.BeginRow(0.0f, 0.0f, 410.0f, 2);
    rowUi.BeginFrame();
    rowUi.Button("A");
    rowUi.Button("B");
    rowUi.Button("C");
    rowUi.EndFrame();

    // Tabs move with left/right.
    const char* tabs[] = { "ONE", "TWO", "THREE" };
    int activeTab = 0;
    input.BeginFrame();
    ui.SetFocus(0);
    frame(right);
    assert(ui.Tabs(tabs, 3, activeTab));
    ui.EndFrame();
    assert(activeTab == 1);

    // Dropdown: accept opens, navigation reaches options, accept selects.
    const char* dropOptions[] = { "ZERO", "ONE" };
    int dropIndex = 0;
    input.BeginFrame();
    ui.SetFocus(0);
    frame(accept);
    assert(!ui.Dropdown("DD", dropIndex, dropOptions, 2)); // opens
    ui.EndFrame();
    input.BeginFrame();
    frame(down);
    ui.Dropdown("DD", dropIndex, dropOptions, 2);
    ui.EndFrame();
    input.BeginFrame();
    frame(down);
    ui.Dropdown("DD", dropIndex, dropOptions, 2);
    ui.EndFrame();
    input.BeginFrame();
    frame(accept);
    const bool selected = ui.Dropdown("DD", dropIndex, dropOptions, 2);
    ui.EndFrame();
    assert(selected);
    assert(dropIndex == 1);

    // Toggle flips on accept.
    bool switchValue = false;
    input.BeginFrame();
    ui.SetFocus(0);
    frame(accept);
    assert(ui.Toggle("SWITCH", switchValue));
    ui.EndFrame();
    assert(switchValue);

    // TextInput consumes lightfeather-input's typed text while focused.
    {
        Input textIn;
        MockCanvas textCanvas;
        Ui textUi(textIn, textCanvas);
        textIn.BeginFrame();
        textIn.OnChar(L'H');
        textIn.OnChar(L'I');
        textIn.OnChar(L'\b');
        textIn.OnChar(L'!');
        std::string name;
        textUi.BeginColumn(0.0f, 0.0f, 300.0f);
        textUi.BeginFrame();
        assert(textUi.TextInput("NAME", name));
        textUi.EndFrame();
        assert(name == "H!");
    }

    // Scrolling clips its viewport and moves with the wheel.
    {
        Input scrollIn;
        MockCanvas scrollCanvas;
        Ui scrollUi(scrollIn, scrollCanvas);
        for (int pass = 0; pass < 2; ++pass) {
            scrollIn.BeginFrame();
            scrollIn.OnMouseMove(20, 20);
            scrollUi.BeginColumn(0.0f, 0.0f, 300.0f);
            scrollUi.BeginFrame();
            if (pass == 1) {
                scrollUi.SetFocus(5); // offscreen item pulls the view down
                scrollIn.OnMouseWheel(-3.0f);
            }
            scrollUi.BeginScroll("list", 100.0f);
            for (int i = 0; i < 10; ++i) scrollUi.Button("ROW");
            scrollUi.EndScroll();
            scrollUi.EndFrame();
        }
        assert(scrollCanvas.clips == 2);
        assert(scrollCanvas.unclips == 2);
        assert(scrollUi.ScrollOffset("list") > 100.0f);
        scrollUi.ResetScroll("list");
        assert(scrollUi.ScrollOffset("list") == 0.0f);
    }

    // Disabled widgets are dimmed and never activate.
    input.BeginFrame();
    ui.SetFocus(0);
    ui.SetEnabled(false);
    frame(accept);
    assert(!ui.Button("DISABLED"));
    ui.EndFrame();
    ui.SetEnabled(true);

    // Tooltip draws only for a hovered item.
    {
        MockCanvas tipCanvas;
        Ui tipUi(input, tipCanvas);
        input.BeginFrame();
        input.OnMouseMove(110, 110);
        tipUi.BeginColumn(100.0f, 100.0f, 400.0f);
        tipUi.BeginFrame();
        tipUi.Button("HOVER");
        const size_t beforeTip = tipCanvas.rects.size();
        tipUi.Tooltip("HINT");
        assert(tipCanvas.rects.size() > beforeTip);
        tipUi.EndFrame();
    }

    // Modal draws a backdrop and a centered panel with widgets inside.
    {
        MockCanvas modalCanvas;
        Ui modalUi(input, modalCanvas);
        input.BeginFrame();
        modalUi.BeginModal(320.0f, 200.0f);
        modalUi.BeginFrame();
        modalUi.Button("OK");
        modalUi.EndFrame();
        modalUi.EndModal();
        assert(modalCanvas.rects.size() > 4);
        // The button sits inside the centered panel (330..630 x 260..460).
        for (const auto& rect : modalCanvas.rects) {
            if (rect[0] > 340.0f && rect[2] < 300.0f) {
                assert(rect[0] >= 322.0f && rect[0] + rect[2] <= 658.0f);
                assert(rect[1] >= 252.0f && rect[1] + rect[3] <= 468.0f);
            }
        }
    }

    // Alignment and indentation shift the drawn text.
    MockCanvas layoutCanvas;
    Ui layoutUi(input, layoutCanvas);
    auto labelX = [&](const char* text, Align align, float indent) {
        layoutCanvas.rects.clear();
        layoutUi.BeginColumn(0.0f, 0.0f, 400.0f);
        layoutUi.Indent(indent);
        layoutUi.BeginFrame();
        layoutUi.Label(text, align);
        layoutUi.EndFrame();
        layoutUi.Unindent(indent);
        return layoutCanvas.rects.empty() ? -1.0f : layoutCanvas.rects.front()[0];
    };
    input.BeginFrame();
    const float leftX = labelX("AB", Align::Left, 0.0f);
    const float centerX = labelX("AB", Align::Center, 0.0f);
    const float rightX = labelX("AB", Align::Right, 0.0f);
    const float indentedX = labelX("AB", Align::Left, 40.0f);
    assert(leftX < centerX && centerX < rightX);
    assert(indentedX == leftX + 40.0f);

    // Text is rasterized into a texture atlas and drawn as textured quads.
    MockCanvas textCanvas;
    Ui textUi(input, textCanvas);
    const float width = textUi.TextWidth("ABC");
    assert(width > 0.0f);
    assert(textUi.TextHeight() > 0.0f);
    textUi.DrawText("ABC", 10.0f, 10.0f, Color{ 1, 1, 1, 1 });
    assert(textCanvas.textures == 1);       // atlas uploaded once
    assert(textCanvas.textured == 3);       // three glyph quads
    assert(textCanvas.batches == 1);        // ...submitted as one batch
    assert(textUi.TextWidth("ABC") == width); // metrics are stable
    textUi.DrawText("abc", 10.0f, 40.0f, Color{ 1, 1, 1, 1 });
    assert(textCanvas.textures == 1);       // still one atlas
    assert(textCanvas.textured == 6);
    assert(textCanvas.batches == 2);
    assert(textCanvas.updates > 0);         // new glyphs streamed into the atlas
    // A long line still batches in chunks of 64 glyphs.
    textUi.DrawText("ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789",
                    10.0f, 80.0f, Color{ 1, 1, 1, 1 });
    assert(textCanvas.batches == 4); // 72 glyphs -> two chunks on top of the two earlier batches

    std::cout << "lightfeather-ui self-test OK (" << canvas.rects.size() << " rects, "
              << textCanvas.textured << " glyph quads)\n";
    return 0;
}
