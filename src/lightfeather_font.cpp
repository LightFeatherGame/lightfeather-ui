// LightFeather UI font: DirectWrite glyph atlases rendered through the DX11 canvas.
//
// DirectWrite (Windows' DirectX text stack) maps UTF-8 codepoints to glyph
// indices, provides typographic metrics and rasterizes antialiased glyph
// coverage into an alpha texture (IDWriteGlyphRunAnalysis::CreateAlphaTexture).
// The coverage is converted to a white RGBA mask, packed into a single atlas
// texture and drawn as batched quads by the D3D11 renderer. No GDI is used.
#include "lightfeather_ui.h"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <vector>
#include <dwrite.h>

namespace lightfeather {
namespace ui {
namespace {

constexpr int kRgbaChannels = 4;
constexpr int kAtlasShelfPadding = 1; // 1-pixel gutter between packed glyphs

// Fallback ratios (fraction of em size) used only if DirectWrite is unavailable.
constexpr float kFallbackAdvanceRatio = 0.56f;
constexpr float kFallbackAscentRatio = 0.90f;

// ClearType subpixel coverage is 3 samples per pixel (3x1 alpha texture).
constexpr size_t kSubpixelSamples = 3;

constexpr uint32_t kInvalidCodepoint = 0xFFFD;
constexpr uint32_t kMaxCodepoint = 0x10FFFF;
constexpr uint32_t kFallbackCodepoint = '?';

// UTF-8 lead/continuation byte layout.
constexpr unsigned char kUtf8AsciiLimit = 0x80;
constexpr unsigned char kUtf8TwoByteLeadMask = 0xE0;
constexpr unsigned char kUtf8TwoByteLead = 0xC0;
constexpr unsigned char kUtf8TwoBytePayloadMask = 0x1F;
constexpr unsigned char kUtf8ThreeByteLeadMask = 0xF0;
constexpr unsigned char kUtf8ThreeByteLead = 0xE0;
constexpr unsigned char kUtf8ThreeBytePayloadMask = 0x0F;
constexpr unsigned char kUtf8FourByteLeadMask = 0xF8;
constexpr unsigned char kUtf8FourByteLead = 0xF0;
constexpr unsigned char kUtf8FourBytePayloadMask = 0x07;
constexpr unsigned char kUtf8ContinuationMask = 0xC0;
constexpr unsigned char kUtf8ContinuationPrefix = 0x80;
constexpr unsigned char kUtf8ContinuationPayloadMask = 0x3F;
constexpr int kUtf8ContinuationBits = 6;

// Decode one UTF-8 codepoint; malformed sequences map to the replacement char.
uint32_t NextCodepoint(const char*& p) {
    const unsigned char c = (unsigned char)*p++;
    if (c < kUtf8AsciiLimit) return c;
    int extra = 0;
    uint32_t cp = 0;
    if ((c & kUtf8TwoByteLeadMask) == kUtf8TwoByteLead) {
        cp = c & kUtf8TwoBytePayloadMask;
        extra = 1;
    } else if ((c & kUtf8ThreeByteLeadMask) == kUtf8ThreeByteLead) {
        cp = c & kUtf8ThreeBytePayloadMask;
        extra = 2;
    } else if ((c & kUtf8FourByteLeadMask) == kUtf8FourByteLead) {
        cp = c & kUtf8FourBytePayloadMask;
        extra = 3;
    } else {
        return kInvalidCodepoint;
    }
    for (int i = 0; i < extra; ++i) {
        const unsigned char next = (unsigned char)*p;
        if ((next & kUtf8ContinuationMask) != kUtf8ContinuationPrefix) return kInvalidCodepoint;
        cp = (cp << kUtf8ContinuationBits) | (next & kUtf8ContinuationPayloadMask);
        ++p;
    }
    return cp;
}

// Shared DirectWrite factory + Segoe UI Semibold font face. Created once on
// first use; glyph sizes come from the per-Font pixel height.
struct DWriteState {
    IDWriteFactory* factory = nullptr;
    IDWriteFontFace* face = nullptr;
    float unitsPerEm = 2048.0f;
    float ascentRatio = kFallbackAscentRatio;
    float descentRatio = 0.25f;
    float lineGapRatio = 0.0f;

    explicit DWriteState(const wchar_t* familyName) {
        const HRESULT hr = DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory),
                                               reinterpret_cast<IUnknown**>(&factory));
        if (FAILED(hr) || !factory) {
            factory = nullptr;
            return;
        }
        IDWriteFontCollection* collection = nullptr;
        if (SUCCEEDED(factory->GetSystemFontCollection(&collection, FALSE)) && collection) {
            UINT32 familyIndex = 0;
            BOOL found = FALSE;
            collection->FindFamilyName(familyName, &familyIndex, &found);
            IDWriteFontFamily* family = nullptr;
            if (SUCCEEDED(collection->GetFontFamily(found ? familyIndex : 0, &family)) && family) {
                IDWriteFont* font = nullptr;
                if (SUCCEEDED(family->GetFirstMatchingFont(DWRITE_FONT_WEIGHT_SEMI_BOLD,
                                                           DWRITE_FONT_STRETCH_NORMAL,
                                                           DWRITE_FONT_STYLE_NORMAL, &font)) && font) {
                    font->CreateFontFace(&face);
                    font->Release();
                }
                family->Release();
            }
            collection->Release();
        }
        if (face) {
            DWRITE_FONT_METRICS metrics = {};
            face->GetMetrics(&metrics);
            if (metrics.designUnitsPerEm > 0) {
                unitsPerEm = (float)metrics.designUnitsPerEm;
                ascentRatio = (float)metrics.ascent / unitsPerEm;
                descentRatio = (float)metrics.descent / unitsPerEm;
                lineGapRatio = (float)(metrics.lineGap > 0 ? metrics.lineGap : 0) / unitsPerEm;
            }
        }
    }

    ~DWriteState() {
        if (face) face->Release();
        if (factory) factory->Release();
    }
};

DWriteState& DWrite(bool serifDisplay) {
    static DWriteState body(L"Segoe UI");
    static DWriteState display(L"Georgia");
    return serifDisplay ? display : body;
}

// Resolve a codepoint to a glyph index and its horizontal advance in pixels.
bool LookupGlyph(DWriteState& dw, uint32_t codepoint, float emSize,
                 uint16_t& glyphIndex, float& advance) {
    if (!dw.face) return false;
    if (codepoint > kMaxCodepoint) codepoint = kFallbackCodepoint;
    if (FAILED(dw.face->GetGlyphIndices(&codepoint, 1, &glyphIndex))) return false;
    if (glyphIndex == 0 && codepoint != '?') {
        // Missing glyph: fall back to '?' so text stays readable.
        uint32_t fallback = kFallbackCodepoint;
        if (SUCCEEDED(dw.face->GetGlyphIndices(&fallback, 1, &glyphIndex)) && glyphIndex == 0) {
            return false;
        }
    }
    DWRITE_GLYPH_METRICS metrics = {};
    if (FAILED(dw.face->GetDesignGlyphMetrics(&glyphIndex, 1, &metrics, FALSE))) return false;
    advance = (float)metrics.advanceWidth * emSize / dw.unitsPerEm;
    return true;
}

} // namespace

// ------------------------------------------------------------
// Construction and text metrics
// ------------------------------------------------------------
Font::Font(int pixelHeight, float strokeWidth, bool serifDisplay)
    : m_pixelHeight(pixelHeight > 0 ? pixelHeight : kDefaultFontPixelHeight),
      m_serifDisplay(serifDisplay) {
    // Small sizes rasterize only a few Latin glyphs; size the atlas per face.
    const int side = m_pixelHeight <= 22 ? 256 : (m_pixelHeight <= 52 ? 512 : 1024);
    m_atlasWidth = side;
    m_atlasHeight = side;
    (void)strokeWidth;
    const float emSize = (float)m_pixelHeight;
    auto& dw = DWrite(m_serifDisplay);
    if (dw.face) {
        m_ascent = (std::max)(1, (int)std::lround(dw.ascentRatio * emSize));
        const float lineRatio = dw.ascentRatio + dw.descentRatio + dw.lineGapRatio;
        m_lineHeight = (std::max)(m_pixelHeight, (int)std::lround(lineRatio * emSize));
    } else {
        m_ascent = (std::max)(1, (int)std::lround(kFallbackAscentRatio * emSize));
        m_lineHeight = m_pixelHeight + (std::max)(2, m_pixelHeight / 6);
    }
    m_atlas.assign((size_t)m_atlasWidth * m_atlasHeight * kRgbaChannels, 0);
}

Font::~Font() = default;

float Font::Measure(const char* utf8) const {
    if (!utf8 || !*utf8) return 0.0f;
    auto& dw = DWrite(m_serifDisplay);
    const float emSize = (float)m_pixelHeight;

    float total = 0.0f;
    for (const char* p = utf8; *p;) {
        const uint32_t cp = NextCodepoint(p);
        if (cp == '\n') continue;
        if (cp < kFontAsciiGlyphCount && m_asciiAdvanceKnown[cp]) {
            total += m_asciiAdvance[cp];
            continue;
        }
        uint16_t glyphIndex = 0;
        float advance = emSize * kFallbackAdvanceRatio;
        if (LookupGlyph(dw, cp, emSize, glyphIndex, advance)) {
            if (cp < kFontAsciiGlyphCount) {
                m_asciiAdvance[cp] = advance;
                m_asciiAdvanceKnown[cp] = true;
            }
        }
        total += advance;
    }
    return total;
}

// ------------------------------------------------------------
// Rasterization and atlas packing
// ------------------------------------------------------------
bool Font::Rasterize(Canvas& canvas, uint32_t codepoint, Glyph& out) {
    auto& dw = DWrite(m_serifDisplay);
    const float emSize = (float)m_pixelHeight;

    uint16_t glyphIndex = 0;
    float advance = emSize * kFallbackAdvanceRatio;
    if (!dw.factory || !dw.face || !LookupGlyph(dw, codepoint, emSize, glyphIndex, advance)) {
        out.advance = advance;
        out.valid = false;
        return false;
    }
    out.advance = advance;
    if (codepoint < kFontAsciiGlyphCount) {
        m_asciiAdvance[codepoint] = advance;
        m_asciiAdvanceKnown[codepoint] = true;
    }

    float glyphAdvance[1] = { advance };
    DWRITE_GLYPH_OFFSET glyphOffset[1] = { { 0.0f, 0.0f } };
    DWRITE_GLYPH_RUN run = {};
    run.fontFace = dw.face;
    run.fontEmSize = emSize;
    run.glyphCount = 1;
    run.glyphIndices = &glyphIndex;
    run.glyphAdvances = glyphAdvance;
    run.glyphOffsets = glyphOffset;
    run.isSideways = FALSE;
    run.bidiLevel = 0;

    IDWriteGlyphRunAnalysis* analysis = nullptr;
    HRESULT hr = dw.factory->CreateGlyphRunAnalysis(&run, 1.0f, nullptr,
        DWRITE_RENDERING_MODE_CLEARTYPE_NATURAL_SYMMETRIC,
        DWRITE_MEASURING_MODE_NATURAL, 0.0f, 0.0f, &analysis);
    if (FAILED(hr) || !analysis) {
        out.valid = false;
        return true;
    }

    RECT bounds = {};
    hr = analysis->GetAlphaTextureBounds(DWRITE_TEXTURE_CLEARTYPE_3x1, &bounds);
    const int w = (int)(bounds.right - bounds.left);
    const int h = (int)(bounds.bottom - bounds.top);
    if (FAILED(hr) || w <= 0 || h <= 0) {
        analysis->Release();
        // Whitespace or zero-ink glyph: advance is kept, no bitmap stored.
        out.valid = false;
        return true;
    }

    // Shelf packing.
    if (m_penX + w + kAtlasShelfPadding > m_atlasWidth) {
        m_penX = kAtlasShelfPadding;
        m_penY += m_rowHeight + kAtlasShelfPadding;
        m_rowHeight = 0;
    }
    if (m_penY + h + kAtlasShelfPadding > m_atlasHeight) {
        analysis->Release();
        out.valid = false;
        return true;
    }
    const int px = m_penX;
    const int py = m_penY;

    const size_t alphaBytes = (size_t)w * (size_t)h * kSubpixelSamples;
    std::vector<uint8_t> alpha(alphaBytes, 0);
    hr = analysis->CreateAlphaTexture(DWRITE_TEXTURE_CLEARTYPE_3x1, &bounds,
                                      alpha.data(), (UINT32)alphaBytes);
    analysis->Release();
    if (FAILED(hr)) {
        out.valid = false;
        return true;
    }

    m_penX += w + kAtlasShelfPadding;
    m_rowHeight = (std::max)(m_rowHeight, h);

    std::vector<uint8_t> rgba((size_t)w * (size_t)h * kRgbaChannels, 0);
    const int pixels = w * h;
    for (int i = 0; i < pixels; ++i) {
        const uint8_t* a = alpha.data() + (size_t)i * kSubpixelSamples;
        // ClearType 3x1 subpixel coverage -> grayscale alpha mask.
        const uint8_t coverage = (uint8_t)(((unsigned)a[0] + (unsigned)a[1] +
                                            (unsigned)a[2] + 1u) / kSubpixelSamples);
        if (coverage == 0) continue;
        uint8_t* d = rgba.data() + (size_t)i * kRgbaChannels;
        d[0] = 255; d[1] = 255; d[2] = 255; d[3] = coverage;
    }

    for (int yy = 0; yy < h; ++yy) {
        std::memcpy(m_atlas.data() + (((size_t)(py + yy) * m_atlasWidth + px) * kRgbaChannels),
                    rgba.data() + (size_t)yy * w * kRgbaChannels, (size_t)w * kRgbaChannels);
    }
    if (m_texture == Canvas::InvalidTexture) {
        m_texture = canvas.CreateTexture(m_atlas.data(), m_atlasWidth, m_atlasHeight);
    } else {
        canvas.UpdateTexture(m_texture, rgba.data(), px, py, w, h);
    }
    if (m_texture == Canvas::InvalidTexture) {
        out.valid = false;
        return false;
    }

    out.w = (float)w;
    out.h = (float)h;
    out.offX = (float)bounds.left;
    out.offY = (float)(m_ascent + bounds.top);
    out.u0 = (float)px / (float)m_atlasWidth;
    out.v0 = (float)py / (float)m_atlasHeight;
    out.u1 = (float)(px + w) / (float)m_atlasWidth;
    out.v1 = (float)(py + h) / (float)m_atlasHeight;
    out.valid = true;
    return true;
}

const Font::Glyph& Font::GetGlyph(Canvas& canvas, uint32_t codepoint) {
    // Hot path: ASCII glyphs are cached as raw pointers (unordered_map
    // references stay valid across rehashes).
    if (codepoint < kFontAsciiGlyphCount && m_asciiGlyphs[codepoint]) return *m_asciiGlyphs[codepoint];
    auto it = m_glyphs.find(codepoint);
    if (it != m_glyphs.end()) {
        if (codepoint < kFontAsciiGlyphCount) m_asciiGlyphs[codepoint] = &it->second;
        return it->second;
    }

    Glyph glyph;
    if (codepoint != '\n' && codepoint >= (uint32_t)' ') {
        Rasterize(canvas, codepoint, glyph);
    }
    const Glyph& stored = m_glyphs.emplace(codepoint, glyph).first->second;
    if (codepoint < kFontAsciiGlyphCount) m_asciiGlyphs[codepoint] = &stored;
    return stored;
}

void Font::Draw(Canvas& canvas, const char* utf8, float x, float y, const Color& color) {
    if (!utf8) return;
    float penX = x;
    float penY = y;
    const char* p = utf8;

    // Collect quads and submit them in chunks: one canvas call per batch
    // instead of one virtual call per glyph.
    TexturedQuad quads[kFontQuadBatchSize];
    int pending = 0;
    auto flush = [&]() {
        if (pending == 0) return;
        if (m_texture != Canvas::InvalidTexture) {
            canvas.TexturedRects(quads, pending, color, m_texture);
        }
        pending = 0;
    };

    while (*p) {
        const uint32_t cp = NextCodepoint(p);
        if (cp == '\n') {
            flush();
            penX = x;
            penY += (float)m_lineHeight;
            continue;
        }
        const Glyph& glyph = GetGlyph(canvas, cp);
        if (glyph.valid) {
            quads[pending++] = { penX + glyph.offX, penY + glyph.offY, glyph.w, glyph.h,
                                 glyph.u0, glyph.v0, glyph.u1, glyph.v1 };
            if (pending == kFontQuadBatchSize) flush();
        }
        penX += glyph.advance;
    }
    flush();
}

} // namespace ui
} // namespace lightfeather
