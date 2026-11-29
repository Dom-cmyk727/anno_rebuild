#include <algorithm>
#include <array>
#include <bit>
#include <fstream>
#include <map>
#include <memory>
#include <tuple>

#include <anno/app/balance_rows.hpp>
#include <anno/app/hud_tabs.hpp>
#include <anno/app/info_preview.hpp>
#include <anno/app/loader.hpp>
#include <anno/app/ui_mock.hpp>
#include <anno/assets/building.hpp>
#include <anno/assets/text.hpp>
#include <anno/formats/tex.hpp>
#include <anno/formats/text.hpp>
#include <anno/formats/zei.hpp>
#include <anno/render/iso.hpp>

namespace anno::app {

namespace {

std::optional<std::vector<std::uint8_t>> read_binary(const std::filesystem::path& path) {
    std::ifstream in(path, std::ios::binary);
    if (!in)
        return std::nullopt;
    std::vector<std::uint8_t> bytes((std::istreambuf_iterator<char>(in)), {});
    return bytes;
}

/// A parsed `.tex` file plus the raw bytes it was parsed from: `formats::tex::Texture::body` and
/// `Palette::entries` are `Bytes` (`std::span<const std::uint8_t>`, non-owning) spans *into that
/// buffer* (bytes.hpp, formats' zero-copy parsing convention), so the buffer must outlive the
/// parsed `TexFile` - keeping only the `TexFile` here (and letting the read buffer fall out of
/// scope) would leave every span inside it dangling.
struct LoadedTex {
    std::vector<std::uint8_t> bytes;
    formats::tex::TexFile file;
};

/// A parsed `.zei` font plus the raw bytes it was parsed from - the same non-owning-`Bytes`
/// lifetime rule as LoadedTex above (`formats::zei::Glyph::data` spans into this buffer).
struct LoadedFont {
    std::vector<std::uint8_t> bytes;
    formats::zei::CharSet charset;
};

/// Caches a parsed `.tex` file (bytes and all, see LoadedTex) and a parsed `.zei` font (see
/// LoadedFont), mirroring `tools/ui_layout.py`'s `_tex_bank`/`_TEX_CACHE` (several elements of the
/// same screen share a file, e.g. every `fenster.tex` id). `compose_screen` and the standalone
/// `anno_ui_mock` tool each construct one locally for the lifetime of a single call/process;
/// `UiTexCache` (ui_mock.hpp) wraps the same class as `Impl` so `draw_live_screen_xrgb`'s
/// live-window caller can keep one across frames (ADR 0004 "Atlases": no re-decode per frame,
/// textures and fonts alike).
class TexCache {
  public:
    explicit TexCache(std::filesystem::path game_dir) : game_dir_(std::move(game_dir)) {}

    /// Decodes texture `tid` of `rel_path` (game-dir-relative, forward slashes per data/ui/
    /// convention) to RGBA, or nullptr when the file or the id is missing. Decoded once and kept
    /// (UI-WINDOW-1 fix round R2: the live window draws the same sprites every frame; decoding
    /// them each time made the tab panels' big backgrounds cost milliseconds per frame).
    const assets::Rgba* decode(const std::string& rel_path, int tid) {
        const auto key = std::make_pair(rel_path, tid);
        if (const auto it = decoded_.find(key); it != decoded_.end())
            return it->second ? &*it->second : nullptr;
        std::optional<assets::Rgba> out;
        if (const formats::tex::TexFile* file = file_of(rel_path)) {
            for (const auto& t : file->textures) {
                if (t.id == static_cast<std::uint32_t>(tid)) {
                    if (auto rgba = assets::to_rgba(*file, t); rgba.ok())
                        out = std::move(rgba).value();
                    break;
                }
            }
        }
        const auto emplaced = decoded_.emplace(key, std::move(out)).first;
        return emplaced->second ? &*emplaced->second : nullptr;
    }

    /// The parsed font at `rel_path` (game-dir-relative), or nullptr when the file is missing or
    /// does not parse as a `.zei` CHARSET.
    const formats::zei::CharSet* font(const std::string& rel_path) {
        const auto it = fonts_.find(rel_path);
        if (it != fonts_.end())
            return it->second ? &it->second->charset : nullptr;
        std::filesystem::path p = rel_path;
        p.make_preferred();
        auto bytes = read_binary(game_dir_ / p);
        if (!bytes) {
            fonts_.emplace(rel_path, std::nullopt);
            return nullptr;
        }
        auto parsed = formats::zei::CharSet::parse(*bytes);
        if (!parsed.ok()) {
            fonts_.emplace(rel_path, std::nullopt);
            return nullptr;
        }
        const auto emplaced =
            fonts_.emplace(rel_path, LoadedFont{std::move(*bytes), std::move(parsed).value()})
                .first;
        return &emplaced->second->charset;
    }

    /// UI-INFO-1: the `[ANLAGEN]` name of Anlagen id `id` in `Texte.dat` (`<id>:<name>`, the
    /// first line of that id; docs/formats/data-text.md), or nullptr when the file, the section
    /// or the id is missing. Texte.dat is read once and kept (raw Windows-1252 bytes, the
    /// encoding `.zei` codes use).
    const std::string* anlagen_name(std::uint32_t id) {
        if (!names_loaded_) {
            names_loaded_ = true;
            if (auto bytes = read_binary(game_dir_ / "Texte.dat")) {
                const auto texte = formats::text::Texte::parse(*bytes);
                if (const auto* section = texte.section("ANLAGEN")) {
                    for (const auto& line : section->lines) {
                        if (const auto entry = formats::text::id_text(line)) {
                            names_.try_emplace(
                                entry->first,
                                std::string(reinterpret_cast<const char*>(entry->second.data()),
                                            entry->second.size()));
                        }
                    }
                }
            }
        }
        const auto it = names_.find(id);
        return it != names_.end() ? &it->second : nullptr;
    }

    /// UI-PLANK-1: line `index` (0-based) of `Texte.dat` section `section` (raw Windows-1252
    /// bytes, as `.zei` codes use them), or nullptr when the file, the section or the line is
    /// missing. Each section is read once and kept.
    const std::string* text_line(const std::string& section, std::size_t index) {
        auto it = sections_.find(section);
        if (it == sections_.end()) {
            std::vector<std::string> lines;
            if (auto bytes = read_binary(game_dir_ / "Texte.dat")) {
                const auto texte = formats::text::Texte::parse(*bytes);
                if (const auto* s = texte.section(section)) {
                    for (const auto& line : s->lines) {
                        lines.emplace_back(reinterpret_cast<const char*>(line.data()), line.size());
                    }
                }
            }
            it = sections_.emplace(section, std::move(lines)).first;
        }
        return index < it->second.size() ? &it->second[index] : nullptr;
    }

    /// UI-INFO-1, UI-INFO-2: the decoded preview sprite of Anlagen id `id` at `rotation`
    /// (sprite set 0, zoom group 0, assets::building::to_rgba), cached per (id, rotation);
    /// nullptr when the entry has none. The frame is the first animation step of rotation block
    /// `rotation`: render::frame_index at time 0, phase 0 - the frame the map draws a building
    /// of that rotation with (docs/render/iso.md "Frame"), so the preview and the map ghost
    /// cannot disagree; rotation 0 is frame 0, as before. Evidence: the GOG preview shows block
    /// (cursor turn) (View.dll 0x100302c0 passes (view turn + cursor property 5) & 3 to the
    /// object draw 0x1001d760; Wine runner shots u2_2520_R1..R4 exact, docs/re/ui.md 2.5). The
    /// cache assumes one `anlagen` file per session (the scene's). UI-INFO-2b: with the frame's
    /// anchor, which places it in the composed picture.
    /// UI-INFO-2d: `set` picks the entry's sprite set (0 = the building, as before).
    const info_preview::Sprite* preview_sprite(std::uint32_t id, std::uint8_t rotation,
                                               const formats::anlagen::AnlagenFile& anlagen,
                                               std::size_t set_index = 0) {
        const auto key = std::tuple{id, rotation, set_index};
        const auto it = previews_.find(key);
        if (it != previews_.end())
            return it->second ? &it->second->sprite : nullptr;
        std::optional<DecodedSprite> decoded;
        if (const auto* entry = anlagen.entry(id);
            entry != nullptr && set_index < entry->gfx.size()) {
            const auto& gfx = entry->gfx[set_index];
            for (const auto& set : gfx.frame_sets) {
                if (set.group != 0)
                    continue;
                if (!set.frames.empty()) {
                    const std::size_t k = render::frame_index(
                        set.frames.size(), render::animation(gfx), rotation, 0, 0);
                    if (k < set.frames.size()) {
                        auto r = assets::building::to_rgba(anlagen, *entry, 0, set.frames[k]);
                        if (r.ok()) {
                            decoded.emplace();
                            decoded->image = std::make_unique<assets::Rgba>(std::move(r).value());
                            decoded->sprite = {decoded->image.get(), set.frames[k].anchor_x,
                                               set.frames[k].anchor_y};
                        }
                    }
                }
                break;
            }
        }
        const auto emplaced = previews_.emplace(key, std::move(decoded)).first;
        return emplaced->second ? &emplaced->second->sprite : nullptr;
    }

    /// UI-INFO-2b: FigurenHeader entry `figure`'s sprite set 0, zoom group 0, one sprite per frame
    /// (the entrance arrows' figure, data/ui/hud.txt `info_preview_arrows figure`), read once;
    /// empty when the entry or its frames are missing.
    const std::vector<info_preview::Sprite>& figure_frames(std::uint16_t figure) {
        const auto it = figures_.find(figure);
        if (it != figures_.end())
            return it->second->sprites;
        auto loaded = std::make_unique<LoadedFigure>();
        // 16: the most view directions the original's figure frame rule has (dir16 with shift 0,
        // info_preview::arrow_frame), so a figure of up to 16 frames is read whole.
        constexpr std::uint32_t kMostDirections = 16;
        auto facings = load_figure_facings(game_dir_, figure, kMostDirections, std::nullopt);
        if (facings.ok()) {
            loaded->facings = std::move(facings).value();
            for (const auto& f : loaded->facings.facings) {
                if (f.frames.empty() || !f.frames.front() || !f.frames.front()->image)
                    break;
                const auto& d = *f.frames.front();
                // facings[k] is frame k mod n: stop where the frames repeat.
                if (d.index != loaded->sprites.size())
                    break;
                loaded->sprites.push_back({d.image.get(), d.frame.anchor_x, d.frame.anchor_y});
            }
        }
        return figures_.emplace(figure, std::move(loaded)).first->second->sprites;
    }

    /// UI-INFO-2b: the composed picture of Anlagen id `id` at `rotation` (info_preview::compose:
    /// the building and, with `arrow_figure`, its CONPO2 entrance arrows), cached per (id,
    /// rotation); nullptr without a building frame at every turn.
    const assets::Rgba* preview_canvas(std::uint32_t id, std::uint8_t rotation,
                                       const formats::anlagen::AnlagenFile& anlagen,
                                       std::optional<std::uint16_t> arrow_figure) {
        const auto key = std::pair{id, rotation};
        const auto it = canvases_.find(key);
        if (it != canvases_.end())
            return it->second ? &*it->second : nullptr;
        info_preview::Input in;
        const auto* entry = anlagen.entry(id);
        if (const auto fp = anlagen.footprint(id)) {
            in.w = fp->first;
            in.h = fp->second;
        }
        bool complete = entry != nullptr;
        for (std::uint8_t r = 0; r < 4 && complete; ++r) {
            const info_preview::Sprite* s = preview_sprite(id, r, anlagen);
            if (s == nullptr)
                complete = false;
            else
                in.building.push_back(*s);
        }
        // UI-INFO-2d (OQ-712): the further sprite sets, up to the type's set slots.
        if (complete) {
            in.building_animated = set_animated(entry->gfx.front());
            in.sets.resize(4);
            const std::size_t n = std::min(entry->gfx.size(), kSetSlots);
            for (std::size_t i = 1; i < n; ++i) {
                const auto& gfx = entry->gfx[i];
                const auto offset = set_offset(gfx);
                for (std::uint8_t r = 0; r < 4; ++r) {
                    if (const info_preview::Sprite* s = preview_sprite(id, r, anlagen, i)) {
                        in.sets[r].push_back(info_preview::SetPart{*s, offset[0], offset[1],
                                                                   offset[2], set_animated(gfx)});
                    }
                }
            }
        }
        if (complete && arrow_figure) {
            if (const auto record = entry->record("OBJECTPOS")) {
                // A malformed record draws no arrows (none in the GOG file: objectpos corpus).
                if (const auto objectpos = formats::objectpos::ObjectPos::parse(*record);
                    objectpos.ok())
                    in.arrows = info_preview::entrance_arrows(objectpos.value());
            }
            if (!in.arrows.empty())
                in.arrow_frames = figure_frames(*arrow_figure);
        }
        std::optional<assets::Rgba> canvas;
        if (complete)
            canvas = info_preview::compose(in, rotation);
        const auto emplaced = canvases_.emplace(key, std::move(canvas)).first;
        return emplaced->second ? &*emplaced->second : nullptr;
    }

  private:
    /// The type's sprite-set slots (+0x244, 4 of 16 bytes; AnnoGame.dll 0x1000bf4c..0x1000bf5e):
    /// the original's own count, kept here because it bounds what the picture composes.
    static constexpr std::size_t kSetSlots = 4;

    /// A sprite set's offset from the footprint centre: the set prefix's f32 at bytes 4, 8, 12
    /// (x, height, y in tiles); zero for a shorter prefix. Measured, not read from the loader
    /// (OQ-750): it beats every other order on the GOG shots (docs/re/ui.md 2.5).
    static std::array<double, 3> set_offset(const formats::figuren::GfxSet& gfx) {
        std::array<double, 3> out{};
        if (gfx.prefix.size() >= 16) {
            for (std::size_t k = 0; k < 3; ++k)
                out[k] = static_cast<double>(
                    std::bit_cast<float>(formats::u32_le(gfx.prefix, 4 + 4 * k)));
        }
        return out;
    }

    /// Whether a sprite set is drawn in the animated list (type slot 0xa4): its display object is
    /// a tHausAnim (prefix byte 2 = 9, or 10 for water; AnnoDisplay.dll factory 0x10025d30)
    /// whose slot 0x60 (0x100046f0) returns a non-zero frame time (ANIM bytes 4..5).
    static bool set_animated(const formats::figuren::GfxSet& gfx) {
        const bool anim_kind = gfx.prefix.size() > 2 && (gfx.prefix[2] == 9 || gfx.prefix[2] == 10);
        return anim_kind && render::animation(gfx).second != 0;
    }

    struct DecodedSprite {
        std::unique_ptr<assets::Rgba> image;
        info_preview::Sprite sprite;
    };
    struct LoadedFigure {
        assets::unit::FacingSprites facings;
        std::vector<info_preview::Sprite> sprites;
    };

    const formats::tex::TexFile* file_of(const std::string& rel_path) {
        const auto it = files_.find(rel_path);
        if (it != files_.end())
            return it->second ? &it->second->file : nullptr;
        std::filesystem::path p = rel_path;
        p.make_preferred();
        auto bytes = read_binary(game_dir_ / p);
        if (!bytes) {
            files_.emplace(rel_path, std::nullopt);
            return nullptr;
        }
        auto parsed = formats::tex::TexFile::parse(*bytes);
        if (!parsed.ok()) {
            files_.emplace(rel_path, std::nullopt);
            return nullptr;
        }
        const auto emplaced =
            files_.emplace(rel_path, LoadedTex{std::move(*bytes), std::move(parsed).value()}).first;
        return &emplaced->second->file;
    }

    std::filesystem::path game_dir_;
    std::map<std::string, std::optional<LoadedTex>> files_;
    std::map<std::string, std::optional<LoadedFont>> fonts_;
    bool names_loaded_ = false;
    std::map<std::uint32_t, std::string> names_;
    std::map<std::string, std::vector<std::string>> sections_;
    std::map<std::tuple<std::uint32_t, std::uint8_t, std::size_t>, std::optional<DecodedSprite>>
        previews_;
    std::map<std::uint16_t, std::unique_ptr<LoadedFigure>> figures_;
    std::map<std::pair<std::uint32_t, std::uint8_t>, std::optional<assets::Rgba>> canvases_;
    std::map<std::pair<std::string, int>, std::optional<assets::Rgba>> decoded_;
};

/// `tools/ui_layout.py blit_rgba`: skips transparent source pixels, clips to the canvas, writes
/// RGB only (the canvas's own alpha stays 255 throughout - compose_screen's output has no alpha).
void blit(assets::Rgba& dst, const assets::Rgba& sprite, int x, int y) {
    for (int sy = 0; sy < sprite.height; ++sy) {
        const int dy = y + sy;
        if (dy < 0 || dy >= dst.height)
            continue;
        const std::size_t srow = static_cast<std::size_t>(sy) * sprite.width * 4;
        const std::size_t drow = static_cast<std::size_t>(dy) * dst.width * 4;
        for (int sx = 0; sx < sprite.width; ++sx) {
            const std::size_t so = srow + static_cast<std::size_t>(sx) * 4;
            if (sprite.pixels[so + 3] == 0)
                continue;
            const int dx = x + sx;
            if (dx < 0 || dx >= dst.width)
                continue;
            const std::size_t d = drow + static_cast<std::size_t>(dx) * 4;
            dst.pixels[d] = sprite.pixels[so];
            dst.pixels[d + 1] = sprite.pixels[so + 1];
            dst.pixels[d + 2] = sprite.pixels[so + 2];
        }
    }
}

/// Like `blit`, but onto a canvas that starts fully transparent (every byte 0) and must track its
/// own alpha correctly rather than rely on the destination already being opaque everywhere (the
/// GPU overlay texture, R1's GPU path - the canvas is composited *over* the live GPU frame by the
/// shader, so a pixel this function never touches must read back alpha 0, not a stray opaque
/// black). A source pixel skips at alpha 0 (unchanged from `blit`); at alpha 255 it is a straight
/// overwrite (chrome sprites are always fully opaque or fully transparent, never partial); a
/// partial alpha (a glyph's own anti-aliased edge, `assets::render_text`) composites with the
/// standard Porter-Duff "over" against whatever (if anything) is already there, so two adjacent
/// partially-transparent writes blend correctly instead of one silently overwriting the other.
void blit_rgba_over(assets::Rgba& dst, const assets::Rgba& sprite, int x, int y) {
    for (int sy = 0; sy < sprite.height; ++sy) {
        const int dy = y + sy;
        if (dy < 0 || dy >= dst.height)
            continue;
        const std::size_t srow = static_cast<std::size_t>(sy) * sprite.width * 4;
        const std::size_t drow = static_cast<std::size_t>(dy) * dst.width * 4;
        for (int sx = 0; sx < sprite.width; ++sx) {
            const std::size_t so = srow + static_cast<std::size_t>(sx) * 4;
            const unsigned sa = sprite.pixels[so + 3];
            if (sa == 0)
                continue;
            const int dx = x + sx;
            if (dx < 0 || dx >= dst.width)
                continue;
            const std::size_t d = drow + static_cast<std::size_t>(dx) * 4;
            const unsigned da = dst.pixels[d + 3];
            if (sa == 255 || da == 0) {
                dst.pixels[d] = sprite.pixels[so];
                dst.pixels[d + 1] = sprite.pixels[so + 1];
                dst.pixels[d + 2] = sprite.pixels[so + 2];
                dst.pixels[d + 3] = static_cast<std::uint8_t>(sa);
                continue;
            }
            const unsigned out_a = sa + da * (255 - sa) / 255;
            for (std::size_t c = 0; c < 3; ++c) {
                const unsigned v =
                    (sprite.pixels[so + c] * sa + dst.pixels[d + c] * da * (255 - sa) / 255) /
                    std::max(out_a, 1U);
                dst.pixels[d + c] = static_cast<std::uint8_t>(v);
            }
            dst.pixels[d + 3] = static_cast<std::uint8_t>(out_a);
        }
    }
}

/// A live element's sprite cut to the element's own `size` when the texture is larger (UI-INFO-1:
/// a gadget draws inside its own rectangle - INFOEXIT's texture is 33 x 38, its View.dll gadget
/// 33 x 35, 0x1002ff95, and the GOG shots show the last three rows as panel, docs/re/ui.md
/// section 2.5). Every other element's size equals its texture's, so nothing else changes.
assets::Rgba crop_to_element(const assets::Rgba& sprite, const UiElement& el) {
    if (!el.has_size || (el.size_w >= sprite.width && el.size_h >= sprite.height))
        return sprite;
    assets::Rgba out;
    out.width = static_cast<std::uint16_t>(std::min<unsigned>(el.size_w, sprite.width));
    out.height = static_cast<std::uint16_t>(std::min<unsigned>(el.size_h, sprite.height));
    out.pixels.resize(static_cast<std::size_t>(out.width) * out.height * 4);
    for (std::size_t y = 0; y < out.height; ++y) {
        std::copy_n(sprite.pixels.begin() + static_cast<std::ptrdiff_t>(y * sprite.width * 4),
                    static_cast<std::size_t>(out.width) * 4,
                    out.pixels.begin() + static_cast<std::ptrdiff_t>(y * out.width * 4));
    }
    return out;
}

/// `cell_icon_tex_id` (tools/ui_layout.py): record index i = row*4+col, three consecutive
/// textures per record (idle, hover, pressed; docs/re/ui.md section 2.4).
int cell_icon_tex_id(int thumb_tex, int col, int row) {
    return thumb_tex + 3 * (row * 4 + col);
}

/// `blit`'s own semantic (skip transparent, clip, overwrite - never blended), packed into
/// viewer.cpp's `buffer_`/`blend_preview` XRGB convention (0x00RRGGBB per `std::uint32_t`)
/// instead of a 4-byte-per-pixel `assets::Rgba`.
void blit_xrgb(std::uint32_t* dst, int dst_w, int dst_h, const assets::Rgba& sprite, int x, int y) {
    for (int sy = 0; sy < sprite.height; ++sy) {
        const int dy = y + sy;
        if (dy < 0 || dy >= dst_h)
            continue;
        const std::size_t srow = static_cast<std::size_t>(sy) * sprite.width * 4;
        const std::size_t drow = static_cast<std::size_t>(dy) * static_cast<std::size_t>(dst_w);
        for (int sx = 0; sx < sprite.width; ++sx) {
            const std::size_t so = srow + static_cast<std::size_t>(sx) * 4;
            if (sprite.pixels[so + 3] == 0)
                continue;
            const int dx = x + sx;
            if (dx < 0 || dx >= dst_w)
                continue;
            const std::uint32_t r = sprite.pixels[so], g = sprite.pixels[so + 1],
                                b = sprite.pixels[so + 2];
            dst[drow + static_cast<std::size_t>(dx)] = (r << 16) | (g << 8) | b;
        }
    }
}

/// Like `blit_xrgb`, but alpha-blends instead of overwriting: `assets::render_text`'s glyph
/// pixels carry a real per-pixel alpha (the level-to-alpha mapping, anno/assets/text.hpp), unlike
/// chrome sprites' binary opaque-or-transparent pixels, so a straight overwrite would draw a hard
/// box around every glyph instead of letting it blend into whatever is already drawn under it
/// (the status bar's own graphic).
void blit_xrgb_alpha(std::uint32_t* dst, int dst_w, int dst_h, const assets::Rgba& sprite, int x,
                     int y) {
    for (int sy = 0; sy < sprite.height; ++sy) {
        const int dy = y + sy;
        if (dy < 0 || dy >= dst_h)
            continue;
        const std::size_t srow = static_cast<std::size_t>(sy) * sprite.width * 4;
        const std::size_t drow = static_cast<std::size_t>(dy) * static_cast<std::size_t>(dst_w);
        for (int sx = 0; sx < sprite.width; ++sx) {
            const std::size_t so = srow + static_cast<std::size_t>(sx) * 4;
            const unsigned alpha = sprite.pixels[so + 3];
            if (alpha == 0)
                continue;
            const int dx = x + sx;
            if (dx < 0 || dx >= dst_w)
                continue;
            const std::uint32_t existing = dst[drow + static_cast<std::size_t>(dx)];
            const unsigned dr = (existing >> 16) & 0xFF, dg = (existing >> 8) & 0xFF,
                           db = existing & 0xFF;
            const unsigned sr = sprite.pixels[so], sg = sprite.pixels[so + 1],
                           sb = sprite.pixels[so + 2];
            const unsigned r = (sr * alpha + dr * (255 - alpha)) / 255;
            const unsigned g = (sg * alpha + dg * (255 - alpha)) / 255;
            const unsigned b = (sb * alpha + db * (255 - alpha)) / 255;
            dst[drow + static_cast<std::size_t>(dx)] = (r << 16) | (g << 8) | b;
        }
    }
}

/// Renders `text` in `font` (assets::render_text) and blends it onto the live buffer at (x, y)
/// with `style`'s colour/alpha, top-left anchored - a no-op when `font` is null (the file was
/// missing or failed to parse) or `text` is empty.
void draw_text_xrgb(std::uint32_t* dst, int dst_w, int dst_h, const formats::zei::CharSet* font,
                    const std::string& text, int x, int y, const assets::TextStyle& style = {}) {
    if (font == nullptr || text.empty())
        return;
    const assets::Rgba image = assets::render_text(*font, text, style);
    blit_xrgb_alpha(dst, dst_w, dst_h, image, x, y);
}

/// `draw_text_xrgb`'s own contract, onto the R1 GPU-overlay canvas (`blit_rgba_over`) instead of
/// the live XRGB buffer.
void draw_text_rgba(assets::Rgba& dst, const formats::zei::CharSet* font, const std::string& text,
                    int x, int y, const assets::TextStyle& style = {}) {
    if (font == nullptr || text.empty())
        return;
    const assets::Rgba image = assets::render_text(*font, text, style);
    blit_rgba_over(dst, image, x, y);
}

/// Whether `type` is allowed per `eligibility` (ascending by id; nullptr or no entry: false -
/// never guessed open, matching ConstructionMenu::click's own rule).
bool live_allowed(const std::vector<std::pair<sim::TypeId, bool>>* eligibility, sim::TypeId type) {
    if (eligibility == nullptr)
        return false;
    const auto it =
        std::lower_bound(eligibility->begin(), eligibility->end(), type,
                         [](const auto& entry, sim::TypeId t) { return entry.first.v < t.v; });
    return it != eligibility->end() && it->first == type && it->second;
}

/// UI-INFO-1: the info panel's text, painted with the colours the GOG shots show for the three
/// `.zei` levels (docs/re/ui.md section 2.5, glyph-match on 15 shots, 0 differing pixels): level 1
/// white, level 2 black, level 3 (66, 61, 66) - all opaque, never blended. Level 3 is the value
/// the 16-bit frame shows (RGB565 (8, 15, 8) expanded); the 24-bit colour the original converts
/// from is not known (OQ-031). This narrows OQ-031 (b) for this panel only; the HUD counters keep
/// TextStyle's own default.
constexpr std::array<std::array<std::uint8_t, 3>, 3> kInfoTextLevels = {
    {{255, 255, 255}, {0, 0, 0}, {66, 61, 66}}};

/// `text` in `font` as one opaque image, each level in its own kInfoTextLevels colour: three
/// render_text passes (one level each at alpha 255, the others at 0) merged - every glyph pixel
/// has exactly one level, so the passes never overlap. `level1` replaces level 1's white
/// (UI-TABS-1 stage B: the balance row's red, the text gadget's colour property 0x1c5; docs/re/
/// ui.md 5.5).
assets::Rgba render_info_text(const formats::zei::CharSet& font, const std::string& text,
                              std::array<std::uint8_t, 3> level1 = kInfoTextLevels[0]) {
    assets::Rgba out;
    for (std::size_t level = 0; level < 3; ++level) {
        assets::TextStyle style;
        style.rgb = level == 0 ? level1 : kInfoTextLevels[level];
        style.level_alpha = {0, 0, 0};
        style.level_alpha[level] = 255;
        assets::Rgba pass = assets::render_text(font, text, style);
        if (level == 0) {
            out = std::move(pass);
            continue;
        }
        for (std::size_t i = 0; i + 3 < pass.pixels.size() && i + 3 < out.pixels.size(); i += 4) {
            if (pass.pixels[i + 3] != 0) {
                std::copy_n(pass.pixels.begin() + static_cast<std::ptrdiff_t>(i), 4,
                            out.pixels.begin() + static_cast<std::ptrdiff_t>(i));
            }
        }
    }
    return out;
}

/// UI-INFO-1: the preview's drop shadow, (66, 65, 66) (RGB565 (8, 16, 8) expanded): the sprite's
/// own silhouette, drawn first at the `info_preview_shadow` offset (docs/re/ui.md section 2.5).
constexpr std::array<std::uint8_t, 3> kPreviewShadow = {66, 65, 66};

/// A preview canvas larger than the `bw` x `bh` box, drawn at the original's size
/// (info_preview::scaled_size, View.dll 0x1001db7f..0x1001dbfc; UI-INFO-2b) by nearest neighbour.
/// The sampling is the PLACEHOLDER (not evidence): the original's scaler is unknown - no tested
/// filter reproduces the scaled GOG previews (OQ-612). Every unproven step of the preview lives
/// here and only here, so it can be kept, gated or replaced on its own. Precondition: the canvas
/// does not fit the box.
assets::Rgba preview_placeholder_fit(const assets::Rgba& sprite, unsigned bw, unsigned bh) {
    const unsigned w = sprite.width, h = sprite.height;
    if (w == 0 || h == 0)
        return sprite;
    auto [nw, nh] = info_preview::scaled_size(w, h, bw, bh);
    nw = std::max(1U, nw);
    nh = std::max(1U, nh);
    assets::Rgba out;
    out.width = static_cast<std::uint16_t>(nw);
    out.height = static_cast<std::uint16_t>(nh);
    out.pixels.assign(static_cast<std::size_t>(nw) * nh * 4, 0);
    for (unsigned y = 0; y < nh; ++y) {
        const auto sy = static_cast<std::size_t>(static_cast<std::uint64_t>(y) * h / nh);
        for (unsigned x = 0; x < nw; ++x) {
            const auto sx = static_cast<std::size_t>(static_cast<std::uint64_t>(x) * w / nw);
            std::copy_n(sprite.pixels.begin() + static_cast<std::ptrdiff_t>((sy * w + sx) * 4), 4,
                        out.pixels.begin() + static_cast<std::ptrdiff_t>(
                                                 (static_cast<std::size_t>(y) * nw + x) * 4));
        }
    }
    return out;
}

/// `sprite` with every pixel outside the rectangle (`cx`, `cy`, `cw`, `ch`) made transparent,
/// when drawn at (`x`, `y`) (the preview gadget clips to its own box).
assets::Rgba clip_to(const assets::Rgba& sprite, int x, int y, int cx, int cy, int cw, int ch) {
    assets::Rgba out = sprite;
    for (int sy = 0; sy < sprite.height; ++sy) {
        for (int sx = 0; sx < sprite.width; ++sx) {
            const int dx = x + sx, dy = y + sy;
            if (dx < cx || dy < cy || dx >= cx + cw || dy >= cy + ch)
                out.pixels[(static_cast<std::size_t>(sy) * sprite.width +
                            static_cast<std::size_t>(sx)) *
                               4 +
                           3] = 0;
        }
    }
    return out;
}

/// UI-PLANK-1 (docs/re/ui.md 2.4, "Banner text"): the text on the construction panel's plank, the
/// open category's line of the element's `text_section` (GOG `TOOLTIP:BAUMENU_EX`; View.dll tab
/// handler 0x1002bf90 takes the entry by tab index, 0x1002c0b8). The tab index is the category's
/// construction.txt `index` - 1. Empty when the element, its section, the category or the line is
/// missing; arming a building or the road leaves it (the handler is its only writer).
std::string plank_text_of(TexCache& cache, const HudLayout& hud,
                          const ConstructionLayout& construction, const std::string& category) {
    const UiElement* el = hud.element("plank_text");
    const ConstructionCategory* c = construction.category(category);
    if (el == nullptr || el->text_section.empty() || c == nullptr || c->index < 1)
        return {};
    const std::string* line =
        cache.text_line(el->text_section, static_cast<std::size_t>(c->index - 1));
    return line != nullptr ? *line : std::string{};
}

/// UI-PAUSE-1/UI-PAUSE-2a: the fixed line of an element with `text_section` and `text_index` (the
/// pause box's "Pause!" and "Continue game", Texte.dat MESSAGEBOX 24 and 16), or empty.
std::string fixed_text_of(TexCache& cache, const HudLayout& hud, const char* element) {
    const UiElement* el = hud.element(element);
    if (el == nullptr || el->text_section.empty() || !el->text_index)
        return {};
    const std::string* line = cache.text_line(el->text_section, *el->text_index);
    return line != nullptr ? *line : std::string{};
}

/// A centred text box (hud.txt `align centre`, docs/re/ui.md 2.5): `text` in the element's font at
/// x = pos_x + size_w / 2 - text_w / 2, y = pos_y, through `blit`. Nothing when the element is
/// missing or incomplete, its font does not load, or `text` is empty.
template <typename Blit>
void draw_centred_text(TexCache& cache, const HudLayout& hud, const UiPlacement& placement,
                       const char* element, const std::string& text, Blit&& blit) {
    const UiElement* el = hud.element(element);
    if (el == nullptr || !el->has_pos || !el->has_size || el->align != "centre" ||
        el->file.empty() || text.empty())
        return;
    const formats::zei::CharSet* font = cache.font(el->file);
    if (font == nullptr)
        return;
    const assets::Rgba image = render_info_text(*font, text);
    const auto [bx, by] = placement.place(el->anchor, el->pos_x, el->pos_y);
    blit(image, centred_text_x(bx, el->size_w, image.width), by);
}

/// UI-INFO-1: everything the info panel draws for `info` over its chrome, through `blit` (an
/// opaque blit of an RGBA image at (x, y): the XRGB or the GPU-overlay path's own). Shared by
/// both paths so the two can never place a figure differently.
template <typename Blit>
void draw_info_content(TexCache& cache, const HudLayout& hud, const UiPlacement& placement,
                       const InfoPanelContent& info, const formats::anlagen::AnlagenFile* anlagen,
                       Blit&& blit) {
    const auto text_box = [&](const char* element, const std::string& text) {
        draw_centred_text(cache, hud, placement, element, text, blit);
    };
    if (const std::string* name = cache.anlagen_name(info.type.v))
        text_box("info_name", *name);
    text_box("info_tools", std::to_string(info.tools));
    text_box("info_wood", std::to_string(info.wood));
    text_box("info_bricks", std::to_string(info.bricks));
    text_box("info_marble", std::to_string(info.marble));
    text_box("info_gold", std::to_string(info.gold));
    if (info.upkeep)
        text_box("info_upkeep", std::to_string(*info.upkeep));

    const UiElement* box = hud.element("info_preview");
    if (anlagen == nullptr || box == nullptr || !box->has_pos || !box->has_size)
        return;
    // UI-INFO-2b: the building and its entrance arrows in one canvas sized over all four turns
    // (info_preview::compose, docs/re/ui.md 2.5); the arrows' figure is layout data.
    std::optional<std::uint16_t> arrow_figure;
    if (const UiElement* arrows = hud.element("info_preview_arrows");
        arrows != nullptr && arrows->figure)
        arrow_figure = static_cast<std::uint16_t>(*arrows->figure);
    const assets::Rgba* sprite =
        cache.preview_canvas(info.type.v, info.rotation, *anlagen, arrow_figure);
    if (sprite == nullptr)
        return;
    // Evidence-backed path: a canvas that fits the box is drawn unscaled and centred (the whole
    // box exact on r2_info_dirt_road, f12_info_field_104, f12_info_field_708 and, with arrows,
    // f12_info_stall_1310 and f12_info_stall_1314; docs/re/ui.md 2.5). A larger one is drawn at
    // the original's size through the one placeholder sampler (preview_placeholder_fit, OQ-612).
    const bool fits = sprite->width <= box->size_w && sprite->height <= box->size_h;
    assets::Rgba fitted =
        fits ? *sprite : preview_placeholder_fit(*sprite, box->size_w, box->size_h);
    // Every decoded pixel is drawn opaque, the A formats' partial levels included - what the
    // reference (tools/ui_layout.py anlagen_preview_rgba) does, so the XRGB path (which never
    // blends) and the GPU overlay (which would) agree. How the original blends those levels in
    // the preview is part of OQ-612.
    for (std::size_t i = 3; i < fitted.pixels.size(); i += 4) {
        if (fitted.pixels[i] != 0)
            fitted.pixels[i] = 255;
    }
    const int bw = static_cast<int>(box->size_w), bh = static_cast<int>(box->size_h);
    const auto [box_x, box_y] = placement.place(box->anchor, box->pos_x, box->pos_y);
    const int x = box_x + (bw - fitted.width) / 2;
    const int y = box_y + (bh - fitted.height) / 2;
    if (const UiElement* shadow = hud.element("info_preview_shadow");
        shadow != nullptr && shadow->has_pos) {
        assets::Rgba silhouette = fitted;
        for (std::size_t i = 0; i + 3 < silhouette.pixels.size(); i += 4) {
            if (silhouette.pixels[i + 3] != 0) {
                silhouette.pixels[i] = kPreviewShadow[0];
                silhouette.pixels[i + 1] = kPreviewShadow[1];
                silhouette.pixels[i + 2] = kPreviewShadow[2];
                silhouette.pixels[i + 3] = 255;
            }
        }
        const int sx = x + shadow->pos_x, sy = y + shadow->pos_y;
        blit(clip_to(silhouette, sx, sy, box_x, box_y, bw, bh), sx, sy);
    }
    blit(clip_to(fitted, x, y, box_x, box_y, bw, bh), x, y);
}

/// UI-TABS-1 stage B: the balance pages' figures (docs/re/ui.md 5.5) over the screen's panel,
/// through `blit` (an opaque blit of an RGBA image at (x, y): the XRGB or the GPU-overlay
/// path's own), shared by both paths as draw_info_content is. Every hud.txt element with a
/// `value` whose `page` is the panel showing draws counters.rows[value] (absent: nothing) in its
/// font, `align right` at pos_x + size_w - text_w, top at pos_y + text_dy, level 1 in
/// `negative_rgb` below 0, cut to its box with `clip box`.
template <typename Blit>
void draw_balance_rows(TexCache& cache, const HudLayout& hud, const UiPlacement& placement,
                       const UiMockSpec& screen, const HudCounters& counters, Blit&& blit) {
    if (counters.rows.empty())
        return;
    const std::string panel = ui_panel_group(hud, screen);
    if (panel.empty())
        return;
    for (const UiElement& el : hud.elements) {
        if (el.value.empty() || el.page != panel || el.align != "right" || !el.has_pos ||
            !el.has_size || el.file.empty())
            continue;
        const auto it = counters.rows.find(el.value);
        if (it == counters.rows.end())
            continue;
        const formats::zei::CharSet* font = cache.font(el.file);
        if (font == nullptr)
            continue;
        std::array<std::uint8_t, 3> level1 = kInfoTextLevels[0];
        if (it->second < 0 && el.negative_rgb) {
            level1 = {static_cast<std::uint8_t>(*el.negative_rgb >> 16),
                      static_cast<std::uint8_t>(*el.negative_rgb >> 8),
                      static_cast<std::uint8_t>(*el.negative_rgb)};
        }
        const assets::Rgba image = render_info_text(*font, balance_text(it->second), level1);
        const auto [bx, by] = placement.place(el.anchor, el.pos_x, el.pos_y);
        const int x = bx + static_cast<int>(el.size_w) - static_cast<int>(image.width);
        const int y = by + el.text_dy;
        if (el.clip_box) {
            blit(clip_to(image, x, y, bx, by, static_cast<int>(el.size_w),
                         static_cast<int>(el.size_h)),
                 x, y);
        } else {
            blit(image, x, y);
        }
    }
}

/// `sprite` cut to at most `w` x `h` pixels, its top-left kept.
assets::Rgba crop_to(const assets::Rgba& sprite, unsigned w, unsigned h) {
    if (w >= sprite.width && h >= sprite.height)
        return sprite;
    assets::Rgba out;
    out.width = static_cast<std::uint16_t>(std::min<unsigned>(w, sprite.width));
    out.height = static_cast<std::uint16_t>(std::min<unsigned>(h, sprite.height));
    out.pixels.resize(static_cast<std::size_t>(out.width) * out.height * 4);
    for (std::size_t y = 0; y < out.height; ++y) {
        std::copy_n(sprite.pixels.begin() + static_cast<std::ptrdiff_t>(y * sprite.width * 4),
                    static_cast<std::size_t>(out.width) * 4,
                    out.pixels.begin() + static_cast<std::ptrdiff_t>(y * out.width * 4));
    }
    return out;
}

/// UI-WINDOW-1: the status bar over [0, placement.statusbar_end), through `blit` (an opaque blit
/// of an RGBA image at (x, y)). At a width some graphic is the original's own choice for
/// (`for_width`) that graphic is drawn once - at 1024 x 768 exactly what `statusbar` always drew.
/// The original's own rule (AnnoFrame.dll 0x10063125..0x10063153) is: width 1152 -> STATUSBAR02,
/// 1280 -> STATUSBAR03, every other width -> STATUSBAR (id 0, 746 px), which at a width the
/// original never offered would leave the bar short of the question mark. Instead, at a width
/// without a `for_width` graphic, the widest graphic that fits is repeated from x 0 and its last
/// copy ends at statusbar_end: the rebuild's adaptation (OQ-614), not the original's picture. At
/// 2542 x 1351 it shows seams at x 1000/1001 and 1262 that the History Edition's capture does
/// not have (HE tiles a graphic of its own, `BOTTOM_BAR_TILEABLE`, absent from the original's
/// files). The graphics without a `pos` take `statusbar`'s position and anchor.
template <typename Blit>
void draw_statusbar(TexCache& cache, const HudLayout& hud, const UiPlacement& placement,
                    Blit&& blit) {
    const UiElement* base = hud.element("statusbar");
    if (base == nullptr || !base->has_pos)
        return;
    const auto [x0, y] = placement.place(base->anchor, base->pos_x, base->pos_y);
    const int span = placement.statusbar_end - x0;
    const UiElement* exact = nullptr;
    const UiElement* widest_fit = nullptr;
    const UiElement* narrowest = nullptr;
    for (const UiElement& e : hud.elements) {
        if (!e.for_width || !e.has_size || e.file.empty() || !e.tex_id)
            continue;
        if (*e.for_width == placement.ui_w)
            exact = &e;
        if (static_cast<int>(e.size_w) <= span &&
            (widest_fit == nullptr || e.size_w > widest_fit->size_w))
            widest_fit = &e;
        if (narrowest == nullptr || e.size_w < narrowest->size_w)
            narrowest = &e;
    }
    const UiElement* pick = exact != nullptr        ? exact
                            : widest_fit != nullptr ? widest_fit
                                                    : narrowest;
    if (pick == nullptr)
        return;
    const auto sprite = cache.decode(pick->file, *pick->tex_id);
    if (!sprite)
        return;
    const assets::Rgba bar = crop_to_element(*sprite, *pick);
    if (exact != nullptr) {
        blit(bar, x0, y);
        return;
    }
    if (span <= 0 || bar.width == 0)
        return;
    if (bar.width >= span) {
        blit(crop_to(bar, static_cast<unsigned>(span), bar.height), x0, y);
        return;
    }
    int x = x0;
    while (x + bar.width < placement.statusbar_end) {
        blit(bar, x, y);
        x += bar.width;
    }
    blit(bar, placement.statusbar_end - bar.width, y);
}

/// UI-WINDOW-1: the right chrome column below the reference's last row, through `blit`. The
/// original fills it with a picture per display mode (AnnoFrame.dll 0x10063304..0x1006331f:
/// 1152 wide -> FUELLER02, 1280 x 960 -> FUELLER01, other 1280 -> FUELLER03; 96, 192 and 256
/// rows, exactly the 864/960/1024-line modes' gap), and FUELLER01/02 are FUELLER03's own top
/// 192/96 rows (byte-identical decoded pixels, checked 2026-11-14). So a gap of at most
/// FUELLER03's height shows its top rows from the reference's bottom down - the original's
/// pixels at its modes. A taller gap has no original: FUELLER03 sits at the bottom (the History
/// Edition's placement, sprite-sad 0.0 at (W - 245, H - 256) on he_s10_hud_idle_win.png) and the
/// stone between is `mainuntergrund` repeated from the top (a rebuild adaptation, OQ-615; HE draws
/// a graphic of its own there, `SIDE_BAR_TILEABLE`).
template <typename Blit>
void draw_column_filler(TexCache& cache, const HudLayout& hud, const UiPlacement& placement,
                        Blit&& blit) {
    const int gap = placement.ui_h - placement.ref_h;
    const UiElement* panel = hud.element("panel");
    const UiElement* filler = hud.element("fueller03");
    if (gap <= 0 || panel == nullptr || !panel->has_pos || filler == nullptr ||
        filler->file.empty() || !filler->tex_id)
        return;
    const int x = placement.place(panel->anchor, panel->pos_x, panel->pos_y).first;
    const auto picture = cache.decode(filler->file, *filler->tex_id);
    if (!picture)
        return;
    if (gap <= picture->height) {
        blit(crop_to(*picture, picture->width, static_cast<unsigned>(gap)), x, placement.ref_h);
        return;
    }
    const int picture_y = placement.ui_h - picture->height;
    if (const UiElement* stone = hud.element("mainuntergrund");
        stone != nullptr && !stone->file.empty() && stone->tex_id) {
        if (const auto tile = cache.decode(stone->file, *stone->tex_id); tile && tile->height > 0) {
            for (int y = placement.ref_h; y < picture_y; y += tile->height) {
                blit(crop_to(*tile, tile->width, static_cast<unsigned>(picture_y - y)), x, y);
            }
        }
    }
    blit(*picture, x, picture_y);
}

/// UI-WINDOW-1 fix round R2 / UI-TABS-1: which of the four tabs (hud.txt `tab_*`) is selected on
/// a screen: the construction tab, or the main tab whose `view` the screen shows.
std::string selected_tab(const HudLayout& hud, const UiMockSpec& screen) {
    if (screen.kind == UiMockScreen::Construction)
        return "tab_construction";
    const std::string view = screen.view.empty() ? hud_first_view(hud) : screen.view;
    for (const UiElement& e : hud.elements)
        if (!e.subtab && e.view == view)
            return e.name;
    return {};
}

/// The four tabs with `selected` in its `frame_selected` and the others in `frame_idle`
/// (hud.txt), through `blit_el(name, tex id)`.
template <typename BlitEl>
void draw_tabs(const HudLayout& hud, const std::string& selected, BlitEl&& blit_el) {
    for (const char* tab : {"tab_construction", "tab_military", "tab_help", "tab_options"}) {
        const UiElement* el = hud.element(tab);
        if (el == nullptr)
            continue;
        const bool on = tab == selected;
        const std::optional<int> frame = on ? el->frame_selected : el->frame_idle;
        blit_el(tab, frame ? frame : el->tex_id);
    }
}

/// Every hud.txt element of the screen's panel group (its `panel` field, ui_panel_group), in file
/// order, through `blit_el`; a sub-tab of the shown view (UI-TABS-1) in its selected frame when it
/// is the screen's sub-tab, else in its idle frame.
template <typename BlitEl>
void draw_panel(const HudLayout& hud, const UiMockSpec& screen, BlitEl&& blit_el) {
    const std::string group = ui_panel_group(hud, screen);
    if (group.empty())
        return;
    const std::string view = screen.view.empty() ? hud_first_view(hud) : screen.view;
    for (const UiElement& e : hud.elements) {
        if (std::find(e.panels.begin(), e.panels.end(), group) == e.panels.end())
            continue;
        if (e.subtab && e.view == view)
            blit_el(e.name, hud_subtab_frame(e, *e.subtab == screen.subtab));
        else
            blit_el(e.name, std::nullopt);
    }
}

/// UI-BUILDCAT-1: the construction menu's category column, one tab per construction.txt category
/// (hud.txt `viewbautab_<index - 1>`, construction_category_tab), the open category's in its
/// `frame_selected` and the others in `frame_idle` (View.dll 0x1002bb4f: VIEWBAUTAB + 2k idle, +1
/// selected; docs/re/ui.md section 2.4). Shown with the grid and with the info/placement panel
/// (r2_place_* shots). A category without a tab element draws nothing for it.
template <typename BlitEl>
void draw_category_tabs(const HudLayout& hud, const ConstructionLayout& construction,
                        const std::string& open_category, BlitEl&& blit_el) {
    for (const ConstructionCategory& cat : construction.categories) {
        const UiElement* el = construction_category_tab(hud, cat);
        if (el == nullptr)
            continue;
        const std::optional<int> frame =
            cat.name == open_category ? el->frame_selected : el->frame_idle;
        blit_el(el->name, frame ? frame : el->tex_id);
    }
}

} // namespace

std::string ui_panel_group(const HudLayout& hud, const UiMockSpec& screen) {
    if (screen.kind == UiMockScreen::Construction)
        return {};
    const std::string view = screen.view.empty() ? hud_first_view(hud) : screen.view;
    const UiElement* e = hud_subtab_element(hud, view, screen.subtab);
    return e != nullptr ? e->body : std::string();
}

int centred_text_x(int box_x, unsigned box_w, int text_w) {
    // Both halves round down (toward minus infinity), so a negative text width (never produced)
    // still follows the same rule.
    const auto floor_half = [](std::int64_t v) { return v >= 0 ? v / 2 : -((-v + 1) / 2); };
    return static_cast<int>(box_x + floor_half(static_cast<std::int64_t>(box_w)) -
                            floor_half(text_w));
}

struct UiTexCache::Impl : TexCache {
    using TexCache::TexCache;
};

UiTexCache::UiTexCache(std::filesystem::path game_dir)
    : impl_(std::make_unique<Impl>(std::move(game_dir))) {}
UiTexCache::~UiTexCache() = default;
const assets::Rgba* UiTexCache::decode(const std::string& rel_path, int tex_id) {
    return impl_->decode(rel_path, tex_id);
}
std::string construction_plank_text(UiTexCache& cache, const HudLayout& hud,
                                    const ConstructionLayout& construction,
                                    const std::string& category) {
    return plank_text_of(cache.impl(), hud, construction, category);
}
UiTexCache::UiTexCache(UiTexCache&&) noexcept = default;
UiTexCache& UiTexCache::operator=(UiTexCache&&) noexcept = default;

std::optional<UiMockSpec> parse_screen_name(const std::string& screen) {
    if (screen == "hud_idle")
        return UiMockSpec{UiMockScreen::Hud, "", "", 0};
    // UI-WINDOW-1 fix round R2's panel names, as views and sub-tabs (UI-TABS-1).
    if (screen == "player_list")
        return UiMockSpec{UiMockScreen::Hud, "", "player", 1};
    if (screen == "info")
        return UiMockSpec{UiMockScreen::Hud, "", "info", 0};
    if (screen == "main_menu")
        return UiMockSpec{UiMockScreen::Hud, "", "options", 0};
    // UI-TABS-1: "<view>.<k>", sub-tab k of a view.
    if (const auto dot = screen.find('.');
        dot != std::string::npos && dot > 0 && dot + 1 < screen.size() && dot + 4 > screen.size()) {
        int k = 0;
        for (std::size_t i = dot + 1; i < screen.size(); ++i) {
            if (screen[i] < '0' || screen[i] > '9')
                return std::nullopt;
            k = k * 10 + (screen[i] - '0');
        }
        return UiMockSpec{UiMockScreen::Hud, "", screen.substr(0, dot), k};
    }
    static const std::array<const char*, 8> kCategories = {
        "public", "roads", "farms", "workshops", "coastal", "mines", "military", "ornamental"};
    for (const auto* cat : kCategories) {
        if (screen == std::string("construction_") + cat)
            return UiMockSpec{UiMockScreen::Construction, cat, "", 0};
    }
    return std::nullopt;
}

formats::Result<assets::Rgba, std::string> compose_screen(const HudLayout& hud,
                                                          const ConstructionLayout& construction,
                                                          const UiMockSpec& screen,
                                                          const std::filesystem::path& game_dir) {
    assets::Rgba canvas;
    canvas.width = static_cast<std::uint16_t>(hud.resolution_w);
    canvas.height = static_cast<std::uint16_t>(hud.resolution_h);
    canvas.pixels.assign(static_cast<std::size_t>(canvas.width) * canvas.height * 4, 0);
    for (std::size_t i = 3; i < canvas.pixels.size(); i += 4)
        canvas.pixels[i] = 255; // opaque throughout; the oracle's output carries no alpha

    TexCache cache(game_dir);
    const bool is_construction = screen.kind == UiMockScreen::Construction;

    auto blit_el = [&](const std::string& name, std::optional<int> tex_id_override = std::nullopt) {
        const UiElement* el = hud.element(name);
        if (!el || !el->has_pos || el->file.empty())
            return;
        const int tid = tex_id_override.value_or(el->tex_id.value_or(0));
        const auto sprite = cache.decode(el->file, tid);
        if (!sprite)
            return;
        blit(canvas, *sprite, el->pos_x, el->pos_y);
    };

    blit_el("weltkarte");
    // UI-MINIMAP-1 fix F1: the scroll's rolled left end, left of the column (hud.txt).
    blit_el("minimap_curl");
    blit_el("mainuntergrund");
    if (!is_construction) {
        blit_el("tab_construction", 8);
        blit_el("tab_military", 13);
        blit_el("tab_help", 10);
        blit_el("tab_options", 11);
    } else {
        blit_el("tab_construction", 12);
        blit_el("tab_military", 9);
        blit_el("tab_help", 10);
        blit_el("tab_options", 11);
    }
    blit_el("statusbar");
    blit_el("gold");
    if (is_construction) {
        blit_el("baumat_tools");
        blit_el("baumat_wood");
        blit_el("baumat_bricks");
        blit_el("baumat_marble");
    }
    blit_el("fragezeichen");
    // UI-STATUS-1 B: the oracle shots' fertility row - each slot's own `segment` (hud.txt: the
    // NORD row 6, 8, 11 every GOG shot shows); a slot without one is on no shot.
    for (std::size_t k = 0; k < fertility_slot_count(hud); ++k) {
        const UiElement* el = hud.element(fertility_slot_name(k));
        if (el != nullptr && el->segment)
            blit_el(el->name, el->tex_id.value_or(0) + *el->segment);
    }
    if (is_construction)
        blit_el("einwohner");
    blit_el("zoom_plus");
    blit_el("zoom_minus");
    blit_el("lupe");
    blit_el("compass_w");
    blit_el("compass_e");
    // UI-WINDOW-1 fix round R2: the idle HUD's own panel (hud.txt `panel player`), mirrored by
    // tools/ui_layout.py compose_screen.
    if (!is_construction) {
        draw_panel(hud, screen,
                   [&](const std::string& name, std::optional<int> tid) { blit_el(name, tid); });
    }

    if (is_construction) {
        blit_el("plankegross");
        draw_category_tabs(
            hud, construction, screen.category,
            [&](const std::string& name, std::optional<int> tid) { blit_el(name, tid); });
        blit_el("abrissicon", 659);

        const int ox = construction.grid.origin_x;
        const int oy = construction.grid.origin_y;
        const int stride = construction.grid.cell_px;
        const auto* cat = construction.category(screen.category);
        const int thumb = cat ? cat->thumb_tex : 0;

        const UiElement* lock_el = hud.element("no_klick");
        const int lock_id = lock_el && lock_el->tex_id ? *lock_el->tex_id : 56;
        const std::string lock_file =
            (lock_el && !lock_el->file.empty()) ? lock_el->file : "toolgfx/fenster.tex";
        const auto lock_sprite = cache.decode(lock_file, lock_id);

        for (const auto& cell : construction.cells) {
            if (cell.category != screen.category)
                continue;
            const int x = ox + cell.col * stride;
            const int y = oy + cell.row * stride;
            if (cell.unlocked && thumb != 0) {
                const auto icon = cache.decode("toolgfx/fenster.tex",
                                               cell_icon_tex_id(thumb, cell.col, cell.row));
                if (icon)
                    blit(canvas, *icon, x, y);
            } else if (!cell.unlocked && lock_sprite) {
                blit(canvas, *lock_sprite, x, y);
            }
        }
    }

    return canvas;
}

std::string fertility_slot_name(std::size_t k) {
    return "rosh_" + std::to_string(k);
}

std::size_t fertility_slot_count(const HudLayout& hud) {
    std::size_t k = 0;
    while (hud.element(fertility_slot_name(k)) != nullptr)
        ++k;
    return k;
}

std::string draw_live_screen_xrgb(std::uint32_t* dst, int dst_w, int dst_h, const HudLayout& hud,
                                  const ConstructionLayout& construction, const MaskLayout& masks,
                                  const UiMockSpec& screen, UiTexCache& cache_wrapper,
                                  const std::vector<std::pair<sim::TypeId, bool>>* eligibility,
                                  const HudCounters& counters, bool placement_open,
                                  bool demolish_mode, bool paused, bool selected_house,
                                  const InfoPanelContent* info,
                                  const formats::anlagen::AnlagenFile* anlagen,
                                  const MinimapOverlay* minimap) {
    if (dst == nullptr || dst_w < hud.resolution_w || dst_h < hud.resolution_h)
        return "draw_live_screen_xrgb: destination smaller than the layout's resolution";
    const UiPlacement placement = place_hud(hud, dst_w, dst_h);

    UiTexCache::Impl& cache = cache_wrapper.impl();
    const bool is_construction = screen.kind == UiMockScreen::Construction;
    // H2: the HUD digit font. MainSmall's digit glyphs (code 0x30-0x39) are byte-identical to
    // MainMedium's and HelpNormal's (checked by hand against the real .zei files, W4-UI-2
    // checkpoint that added this - same underlying konvertchars-built font at this size), so
    // which of the three names "the" original draws here does not change a single rendered
    // pixel; MainSmall is picked only because its name best fits a compact status-bar readout.
    // Null (missing/unparseable file) silently draws nothing - `draw_text_xrgb`'s own contract.
    const formats::zei::CharSet* digit_font = cache.font("toolgfx/mainsmall.zei");
    // UI-WINDOW-1 fix round R2, UI-STATUS-1 B: the materials (icons and digits) show whenever the
    // caller has a city's figures for them, and the residents (icon and digits) on their own: a
    // city of the local player shows both, another player's city that knows the local player only
    // the residents (AnnoFrame 0x10063aa0: flag 1 the residents, flag 4 the materials;
    // docs/re/ui.md 5.6), on every screen.
    const bool materials_shown =
        counters.tools || counters.wood || counters.bricks || counters.marble;
    const bool residents_shown = counters.residents.has_value();

    // Mirrors compose_screen's own blit_el exactly (ADR 0004 R1: a divergence here is a bug, not
    // a second design); the only difference from compose_screen below is the lock source.
    auto blit_el = [&](const std::string& name, std::optional<int> tex_id_override = std::nullopt) {
        const UiElement* el = hud.element(name);
        if (!el || !el->has_pos || el->file.empty())
            return;
        const int tid = tex_id_override.value_or(el->tex_id.value_or(0));
        const auto sprite = cache.decode(el->file, tid);
        if (!sprite)
            return;
        const auto [x, y] = placement.place(el->anchor, el->pos_x, el->pos_y);
        // Only a sprite larger than its element is copied and cut (crop_to_element).
        if (el->has_size && (el->size_w < sprite->width || el->size_h < sprite->height))
            blit_xrgb(dst, dst_w, dst_h, crop_to_element(*sprite, *el), x, y);
        else
            blit_xrgb(dst, dst_w, dst_h, *sprite, x, y);
    };
    const auto blit_image = [&](const assets::Rgba& image, int x, int y) {
        blit_xrgb(dst, dst_w, dst_h, image, x, y);
    };

    // UI-MINIMAP-1 B1: the minimap under the chrome (AnnoFrame draws it first; WELTKARTE's
    // diamond hole shows it, docs/re/ui.md 2.9).
    if (minimap != nullptr) {
        if (minimap->raster != nullptr)
            blit_image(*minimap->raster, minimap->x, minimap->y);
        const std::uint32_t box = (std::uint32_t{minimap->box_rgb[0]} << 16) |
                                  (std::uint32_t{minimap->box_rgb[1]} << 8) | minimap->box_rgb[2];
        for (const auto& [x, y] : minimap->box)
            if (x >= 0 && y >= 0 && x < dst_w && y < dst_h)
                dst[static_cast<std::size_t>(y) * static_cast<std::size_t>(dst_w) +
                    static_cast<std::size_t>(x)] = box;
        // B2: the markers over the box.
        for (const MinimapPixel& m : minimap->marks)
            if (m.x >= 0 && m.y >= 0 && m.x < dst_w && m.y < dst_h)
                dst[static_cast<std::size_t>(m.y) * static_cast<std::size_t>(dst_w) +
                    static_cast<std::size_t>(m.x)] = m.rgb & 0xffffffU;
    }
    blit_el("weltkarte");
    // UI-MINIMAP-1 fix F1: the scroll's rolled left end, left of the column (hud.txt).
    blit_el("minimap_curl");
    blit_el("mainuntergrund");
    draw_column_filler(cache, hud, placement, blit_image);
    // UI-WINDOW-1 fix round R2: the selected tab follows the screen (hud.txt frame_selected /
    // frame_idle; the same frames as before for the idle HUD and the construction menu).
    draw_tabs(hud, selected_tab(hud, screen),
              [&](const char* name, std::optional<int> tid) { blit_el(name, tid); });
    draw_statusbar(cache, hud, placement, blit_image);
    blit_el("gold");
    // H2: the digit font's measured glyph height (MainSmall '0' is 25 px tall, zei.md) and each
    // counter's own masks.txt rectangle (ADR 0004 R1: "no coordinate lives in code" - the same
    // rule category_at() follows for hud.txt's `viewbautab_0`). Left-aligned at the rectangle's
    // own left edge, vertically centred in its band by the glyph height; plain decimal digits, no
    // thousands separator (no RE evidence for one). A counter whose named mask is missing draws
    // nothing for it, never a guessed position. The colour/alpha mapping of the font's three
    // levels is a flagged default, not an RE fact - OQ-031.
    constexpr int kDigitGlyphH = 25;
    const auto digit_origin =
        [&masks, &placement](const std::string& mask_name) -> std::optional<std::pair<int, int>> {
        const UiMask* m = masks.mask(mask_name);
        if (m == nullptr)
            return std::nullopt;
        const auto [x, y] = placement.place(m->anchor, m->pos_x, m->pos_y);
        return std::make_pair(x, y + (static_cast<int>(m->size_h) - kDigitGlyphH) / 2);
    };
    // The gold counter, shown on both the idle HUD and the construction screen (OQ-538's own
    // evidence: "On hud_idle_running the bar shows gold"). data/ui/masks.txt `gold_digits` - the
    // same sprite-sad measurement the chrome rectangles above were measured by; nothing drew into
    // it until this checkpoint, so it stayed a mask.
    if (counters.gold) {
        if (const auto pos = digit_origin("gold_digits")) {
            draw_text_xrgb(dst, dst_w, dst_h, digit_font, std::to_string(*counters.gold),
                           pos->first, pos->second);
        }
    }
    if (materials_shown) {
        blit_el("baumat_tools");
        blit_el("baumat_wood");
        blit_el("baumat_bricks");
        blit_el("baumat_marble");
        // H2: the four build-material counters - construction-screen only (OQ-538, resolved:
        // "tools/wood/bricks digits are absent" from the idle HUD). masks.txt
        // baumat_{tools,wood,bricks,marble}_d, in that order (OQ-538's own segment order). Values
        // are the caller's (whole tons, already converted from the city's 8.8-fixed-point stock
        // by goods identity - HudCounters's own doc comment); this function only formats and
        // draws.
        if (counters.tools) {
            if (const auto pos = digit_origin("baumat_tools_d")) {
                draw_text_xrgb(dst, dst_w, dst_h, digit_font, std::to_string(*counters.tools),
                               pos->first, pos->second);
            }
        }
        if (counters.wood) {
            if (const auto pos = digit_origin("baumat_wood_d")) {
                draw_text_xrgb(dst, dst_w, dst_h, digit_font, std::to_string(*counters.wood),
                               pos->first, pos->second);
            }
        }
        if (counters.bricks) {
            if (const auto pos = digit_origin("baumat_bricks_d")) {
                draw_text_xrgb(dst, dst_w, dst_h, digit_font, std::to_string(*counters.bricks),
                               pos->first, pos->second);
            }
        }
        if (counters.marble) {
            if (const auto pos = digit_origin("baumat_marble_d")) {
                draw_text_xrgb(dst, dst_w, dst_h, digit_font, std::to_string(*counters.marble),
                               pos->first, pos->second);
            }
        }
    }
    blit_el("fragezeichen");
    // UI-STATUS-1 B: the fertility row, slot k the k-th segment the caller gives (tex_id + segment,
    // hud.txt rosh_<k>); the green bars are not drawn (OQ-702).
    for (std::size_t k = 0; k < counters.fertility.size() && k < fertility_slot_count(hud); ++k) {
        const UiElement* el = hud.element(fertility_slot_name(k));
        if (el != nullptr)
            blit_el(el->name, el->tex_id.value_or(0) + static_cast<int>(counters.fertility[k]));
    }
    if (residents_shown) {
        blit_el("einwohner");
        // H2: the residents counter - construction-screen only, same as the icon itself
        // (docs/re/ui.md 2.1: `STATUSBAR_EINWOHNER` is "absent from pass-2 idle"). masks.txt
        // `einwohner_digits` - a real measured rectangle; what format the original draws inside
        // it (a plain count vs. e.g. a ratio) is open - OQ-564 already covers "alignment within a
        // measured rectangle is not itself evidence".
        if (counters.residents) {
            if (const auto pos = digit_origin("einwohner_digits")) {
                draw_text_xrgb(dst, dst_w, dst_h, digit_font, std::to_string(*counters.residents),
                               pos->first, pos->second);
            }
        }
    }
    blit_el("zoom_plus");
    blit_el("zoom_minus");
    blit_el("lupe");
    blit_el("compass_w");
    blit_el("compass_e");
    // UI-WINDOW-1 fix round R2: the selected tab's panel, static chrome only (hud.txt `panel`;
    // its names and figures are UI-TABS-1).
    draw_panel(hud, screen,
               [&](const std::string& name, std::optional<int> tid) { blit_el(name, tid); });
    // UI-TABS-1 stage B: the balance pages' figures over the panel (docs/re/ui.md 5.5).
    draw_balance_rows(cache, hud, placement, screen, counters,
                      [&](const assets::Rgba& image, int x, int y) {
                          blit_xrgb(dst, dst_w, dst_h, image, x, y);
                      });

    if (is_construction) {
        blit_el("plankegross");
        draw_centred_text(cache, hud, placement, "plank_text",
                          plank_text_of(cache, hud, construction, screen.category),
                          [&](const assets::Rgba& image, int x, int y) {
                              blit_xrgb(dst, dst_w, dst_h, image, x, y);
                          });
        draw_category_tabs(
            hud, construction, screen.category,
            [&](const std::string& name, std::optional<int> tid) { blit_el(name, tid); });
        if (placement_open) {
            // C1/C6: the building info/placement panel, drawn instead of the grid - the two
            // occupy the same screen region (this function's own doc comment) and
            // ConstructionMenu::click already resolves the pickaxe/cancel-X overlap by this same
            // flag, so the drawing follows the same split. Every element here is a real
            // sprite-sad-measured position (data/ui/hud.txt, shot r2_info_pioneer_house). The
            // cost/upkeep icons are baked into INFOUNTERGRUND; the name, preview and figures are
            // UI-INFO-1's draw_info_content (docs/re/ui.md section 2.5).
            blit_el("info_panel");
            blit_el("infoexit");
            blit_el("rotate_left");
            blit_el("rotate_right");
            // Not betriebskosten: its icon is already part of INFOUNTERGRUND, and blitting
            // B_Betriebskosten.tex on top changes 1477 pixels the original does not change
            // (UI-INFO-1, docs/re/ui.md section 2.5).
            if (info != nullptr) {
                draw_info_content(cache, hud, placement, *info, anlagen,
                                  [&](const assets::Rgba& image, int x, int y) {
                                      blit_xrgb(dst, dst_w, dst_h, image, x, y);
                                  });
            }
        } else {
            // ADR 0004 row 5: 660 while demolishing, 659 otherwise (docs/re/ui.md line 192).
            blit_el("abrissicon", demolish_mode ? 660 : 659);

            const auto [ox, oy] = placement.place(
                construction.grid.anchor, construction.grid.origin_x, construction.grid.origin_y);
            const int stride = construction.grid.cell_px;
            const auto* cat = construction.category(screen.category);
            const int thumb = cat ? cat->thumb_tex : 0;

            const UiElement* lock_el = hud.element("no_klick");
            const int lock_id = lock_el && lock_el->tex_id ? *lock_el->tex_id : 56;
            const std::string lock_file =
                (lock_el && !lock_el->file.empty()) ? lock_el->file : "toolgfx/fenster.tex";
            const auto lock_sprite = cache.decode(lock_file, lock_id);

            for (const auto& cell : construction.cells) {
                if (cell.category != screen.category)
                    continue;
                const int x = ox + cell.col * stride;
                const int y = oy + cell.row * stride;
                // C2: the sim's live eligibility is the lock authority, never the cell's own
                // static `unlocked` field (compose_screen's oracle-matching behaviour keeps that
                // field, since its job is to match the *original's* fixed Citizen-start
                // screenshot).
                const bool allowed = live_allowed(eligibility, sim::TypeId{cell.id});
                if (allowed && thumb != 0) {
                    const auto icon = cache.decode("toolgfx/fenster.tex",
                                                   cell_icon_tex_id(thumb, cell.col, cell.row));
                    if (icon)
                        blit_xrgb(dst, dst_w, dst_h, *icon, x, y);
                } else if (!allowed && lock_sprite) {
                    blit_xrgb(dst, dst_w, dst_h, *lock_sprite, x, y);
                }
            }
        }
    }

    // ADR 0004 row 18 (W4-NEXT-2 K): the selected-house panel, idle HUD only (never together
    // with the construction menu - same split as placement_open above). Only what is sprite-sad
    // measured is drawn: the plate, the portrait, and the row's first need icon (OQ-569/OQ-570
    // cover the rest - not drawn).
    if (!is_construction && selected_house) {
        blit_el("pionier_bk");
        blit_el("house_portrait");
        blit_el("need_icon_0");
    }

    // ADR 0004 row 10: "parchment over the map, HUD chrome stays" (docs/re/ui.md line 643).
    // Drawn last, after every HUD/menu element above, so it sits over the map but never hides
    // the chrome already blitted this frame.
    if (paused) {
        blit_el("pause_parchment");
        blit_el("pause_button");
        // UI-PAUSE-1: the box's text and the button's label (MainSmall.zei, glyph-exact on
        // f15_pause).
        for (const char* name : {"pause_text", "pause_label"}) {
            draw_centred_text(cache, hud, placement, name, fixed_text_of(cache, hud, name),
                              [&](const assets::Rgba& image, int x, int y) {
                                  blit_xrgb(dst, dst_w, dst_h, image, x, y);
                              });
        }
    }

    return "";
}

std::string draw_live_screen_rgba_into(
    assets::Rgba& canvas, int w, int h, const HudLayout& hud,
    const ConstructionLayout& construction, const MaskLayout& masks, const UiMockSpec& screen,
    UiTexCache& cache_wrapper, const std::vector<std::pair<sim::TypeId, bool>>* eligibility,
    const HudCounters& counters, bool placement_open, bool demolish_mode, bool paused,
    bool selected_house, const InfoPanelContent* info, const formats::anlagen::AnlagenFile* anlagen,
    const MinimapOverlay* minimap) {
    if (w < hud.resolution_w || h < hud.resolution_h || w > 0xFFFF || h > 0xFFFF)
        return std::string("draw_live_screen_rgba: destination smaller than the layout's "
                           "resolution, or larger than an assets::Rgba holds");
    const UiPlacement placement = place_hud(hud, w, h);

    // The GPU path's CPU-side half: the same live state draw_live_screen_xrgb composes into the
    // CPU buffer, composed here instead into a canvas that starts fully transparent (so it can be
    // uploaded as one texture and blended *over* the GPU-rendered frame by a full-screen pass -
    // gpu.wgsl's `ui_overlay_fs`, viewer.cpp's draw_gpu). A separate function from
    // draw_live_screen_xrgb, not shared code, but over the same data/ui/ layouts and the same
    // live eligibility/counters/digit-rectangle lookups - the real safety net against the two
    // drifting apart is each path's own pixel comparison against the UI.1 oracle
    // (ui_mock_matches_oracle / live_screen_matches_oracle --renderer gpu), not independent
    // implementation of the digit literals.
    UiTexCache::Impl& cache = cache_wrapper.impl();
    const bool is_construction = screen.kind == UiMockScreen::Construction;
    const formats::zei::CharSet* digit_font = cache.font("toolgfx/mainsmall.zei");
    // UI-WINDOW-1 fix round R2, UI-STATUS-1 B: the materials (icons and digits) show whenever the
    // caller has a city's figures for them, and the residents (icon and digits) on their own: a
    // city of the local player shows both, another player's city that knows the local player only
    // the residents (AnnoFrame 0x10063aa0: flag 1 the residents, flag 4 the materials;
    // docs/re/ui.md 5.6), on every screen.
    const bool materials_shown =
        counters.tools || counters.wood || counters.bricks || counters.marble;
    const bool residents_shown = counters.residents.has_value();

    canvas.width = static_cast<std::uint16_t>(w);
    canvas.height = static_cast<std::uint16_t>(h);
    canvas.pixels.assign(static_cast<std::size_t>(w) * static_cast<std::size_t>(h) * 4, 0);

    auto blit_el = [&](const std::string& name, std::optional<int> tex_id_override = std::nullopt) {
        const UiElement* el = hud.element(name);
        if (!el || !el->has_pos || el->file.empty())
            return;
        const int tid = tex_id_override.value_or(el->tex_id.value_or(0));
        const auto sprite = cache.decode(el->file, tid);
        if (!sprite)
            return;
        const auto [x, y] = placement.place(el->anchor, el->pos_x, el->pos_y);
        // Only a sprite larger than its element is copied and cut (crop_to_element).
        if (el->has_size && (el->size_w < sprite->width || el->size_h < sprite->height))
            blit_rgba_over(canvas, crop_to_element(*sprite, *el), x, y);
        else
            blit_rgba_over(canvas, *sprite, x, y);
    };
    const auto blit_image = [&](const assets::Rgba& image, int x, int y) {
        blit_rgba_over(canvas, image, x, y);
    };

    // UI-MINIMAP-1 B1: the minimap under the chrome (draw_live_screen_xrgb's own copy).
    if (minimap != nullptr) {
        if (minimap->raster != nullptr)
            blit_image(*minimap->raster, minimap->x, minimap->y);
        for (const auto& [x, y] : minimap->box) {
            if (x < 0 || y < 0 || x >= w || y >= h)
                continue;
            const std::size_t d = (static_cast<std::size_t>(y) * static_cast<std::size_t>(w) +
                                   static_cast<std::size_t>(x)) *
                                  4;
            canvas.pixels[d] = minimap->box_rgb[0];
            canvas.pixels[d + 1] = minimap->box_rgb[1];
            canvas.pixels[d + 2] = minimap->box_rgb[2];
            canvas.pixels[d + 3] = 255;
        }
        // B2: the markers over the box.
        for (const MinimapPixel& m : minimap->marks) {
            if (m.x < 0 || m.y < 0 || m.x >= w || m.y >= h)
                continue;
            const std::size_t d = (static_cast<std::size_t>(m.y) * static_cast<std::size_t>(w) +
                                   static_cast<std::size_t>(m.x)) *
                                  4;
            canvas.pixels[d] = static_cast<std::uint8_t>((m.rgb >> 16) & 0xffU);
            canvas.pixels[d + 1] = static_cast<std::uint8_t>((m.rgb >> 8) & 0xffU);
            canvas.pixels[d + 2] = static_cast<std::uint8_t>(m.rgb & 0xffU);
            canvas.pixels[d + 3] = 255;
        }
    }
    blit_el("weltkarte");
    // UI-MINIMAP-1 fix F1: the scroll's rolled left end, left of the column (hud.txt).
    blit_el("minimap_curl");
    blit_el("mainuntergrund");
    draw_column_filler(cache, hud, placement, blit_image);
    // UI-WINDOW-1 fix round R2: the selected tab follows the screen (hud.txt frame_selected /
    // frame_idle; the same frames as before for the idle HUD and the construction menu).
    draw_tabs(hud, selected_tab(hud, screen),
              [&](const char* name, std::optional<int> tid) { blit_el(name, tid); });
    draw_statusbar(cache, hud, placement, blit_image);
    blit_el("gold");
    // H2: masks.txt's own measured rectangles (ADR 0004 R1 - see draw_live_screen_xrgb's own
    // comment on digit_origin, mirrored here).
    constexpr int kDigitGlyphH = 25;
    const auto digit_origin =
        [&masks, &placement](const std::string& mask_name) -> std::optional<std::pair<int, int>> {
        const UiMask* m = masks.mask(mask_name);
        if (m == nullptr)
            return std::nullopt;
        const auto [x, y] = placement.place(m->anchor, m->pos_x, m->pos_y);
        return std::make_pair(x, y + (static_cast<int>(m->size_h) - kDigitGlyphH) / 2);
    };
    if (counters.gold) {
        if (const auto pos = digit_origin("gold_digits")) {
            draw_text_rgba(canvas, digit_font, std::to_string(*counters.gold), pos->first,
                           pos->second);
        }
    }
    if (materials_shown) {
        blit_el("baumat_tools");
        blit_el("baumat_wood");
        blit_el("baumat_bricks");
        blit_el("baumat_marble");
        if (counters.tools) {
            if (const auto pos = digit_origin("baumat_tools_d")) {
                draw_text_rgba(canvas, digit_font, std::to_string(*counters.tools), pos->first,
                               pos->second);
            }
        }
        if (counters.wood) {
            if (const auto pos = digit_origin("baumat_wood_d")) {
                draw_text_rgba(canvas, digit_font, std::to_string(*counters.wood), pos->first,
                               pos->second);
            }
        }
        if (counters.bricks) {
            if (const auto pos = digit_origin("baumat_bricks_d")) {
                draw_text_rgba(canvas, digit_font, std::to_string(*counters.bricks), pos->first,
                               pos->second);
            }
        }
        if (counters.marble) {
            if (const auto pos = digit_origin("baumat_marble_d")) {
                draw_text_rgba(canvas, digit_font, std::to_string(*counters.marble), pos->first,
                               pos->second);
            }
        }
    }
    blit_el("fragezeichen");
    // UI-STATUS-1 B: the fertility row, slot k the k-th segment the caller gives (tex_id + segment,
    // hud.txt rosh_<k>); the green bars are not drawn (OQ-702).
    for (std::size_t k = 0; k < counters.fertility.size() && k < fertility_slot_count(hud); ++k) {
        const UiElement* el = hud.element(fertility_slot_name(k));
        if (el != nullptr)
            blit_el(el->name, el->tex_id.value_or(0) + static_cast<int>(counters.fertility[k]));
    }
    if (residents_shown) {
        blit_el("einwohner");
        if (counters.residents) {
            if (const auto pos = digit_origin("einwohner_digits")) {
                draw_text_rgba(canvas, digit_font, std::to_string(*counters.residents), pos->first,
                               pos->second);
            }
        }
    }
    blit_el("zoom_plus");
    blit_el("zoom_minus");
    blit_el("lupe");
    blit_el("compass_w");
    blit_el("compass_e");
    // UI-WINDOW-1 fix round R2: the selected tab's panel, static chrome only (hud.txt `panel`;
    // its names and figures are UI-TABS-1).
    draw_panel(hud, screen,
               [&](const std::string& name, std::optional<int> tid) { blit_el(name, tid); });
    // UI-TABS-1 stage B: the balance pages' figures over the panel (docs/re/ui.md 5.5).
    draw_balance_rows(
        cache, hud, placement, screen, counters,
        [&](const assets::Rgba& image, int x, int y) { blit_rgba_over(canvas, image, x, y); });

    if (is_construction) {
        blit_el("plankegross");
        draw_centred_text(
            cache, hud, placement, "plank_text",
            plank_text_of(cache, hud, construction, screen.category),
            [&](const assets::Rgba& image, int x, int y) { blit_rgba_over(canvas, image, x, y); });
        draw_category_tabs(
            hud, construction, screen.category,
            [&](const std::string& name, std::optional<int> tid) { blit_el(name, tid); });
        if (placement_open) {
            blit_el("info_panel");
            blit_el("infoexit");
            blit_el("rotate_left");
            blit_el("rotate_right");
            // Not betriebskosten: its icon is already part of INFOUNTERGRUND, and blitting
            // B_Betriebskosten.tex on top changes 1477 pixels the original does not change
            // (UI-INFO-1, docs/re/ui.md section 2.5).
            if (info != nullptr) {
                draw_info_content(cache, hud, placement, *info, anlagen,
                                  [&](const assets::Rgba& image, int x, int y) {
                                      blit_rgba_over(canvas, image, x, y);
                                  });
            }
        } else {
            // ADR 0004 row 5: 660 while demolishing, 659 otherwise (docs/re/ui.md line 192).
            blit_el("abrissicon", demolish_mode ? 660 : 659);

            const auto [ox, oy] = placement.place(
                construction.grid.anchor, construction.grid.origin_x, construction.grid.origin_y);
            const int stride = construction.grid.cell_px;
            const auto* cat = construction.category(screen.category);
            const int thumb = cat ? cat->thumb_tex : 0;

            const UiElement* lock_el = hud.element("no_klick");
            const int lock_id = lock_el && lock_el->tex_id ? *lock_el->tex_id : 56;
            const std::string lock_file =
                (lock_el && !lock_el->file.empty()) ? lock_el->file : "toolgfx/fenster.tex";
            const auto lock_sprite = cache.decode(lock_file, lock_id);

            for (const auto& cell : construction.cells) {
                if (cell.category != screen.category)
                    continue;
                const int x = ox + cell.col * stride;
                const int y = oy + cell.row * stride;
                const bool allowed = live_allowed(eligibility, sim::TypeId{cell.id});
                if (allowed && thumb != 0) {
                    const auto icon = cache.decode("toolgfx/fenster.tex",
                                                   cell_icon_tex_id(thumb, cell.col, cell.row));
                    if (icon)
                        blit_rgba_over(canvas, *icon, x, y);
                } else if (!allowed && lock_sprite) {
                    blit_rgba_over(canvas, *lock_sprite, x, y);
                }
            }
        }
    }

    // ADR 0004 row 18 (W4-NEXT-2 K): same split and same measured-only elements as
    // draw_live_screen_xrgb's own copy of this block.
    if (!is_construction && selected_house) {
        blit_el("pionier_bk");
        blit_el("house_portrait");
        blit_el("need_icon_0");
    }

    // ADR 0004 row 10: "parchment over the map, HUD chrome stays" (docs/re/ui.md line 643);
    // drawn last, same reasoning as draw_live_screen_xrgb's own copy of this comment.
    if (paused) {
        blit_el("pause_parchment");
        blit_el("pause_button");
        // UI-PAUSE-1: the box's text and the button's label (MainSmall.zei, glyph-exact on
        // f15_pause).
        for (const char* name : {"pause_text", "pause_label"}) {
            draw_centred_text(cache, hud, placement, name, fixed_text_of(cache, hud, name),
                              [&](const assets::Rgba& image, int x, int y) {
                                  blit_rgba_over(canvas, image, x, y);
                              });
        }
    }

    return "";
}

formats::Result<assets::Rgba, std::string>
draw_live_screen_rgba(int w, int h, const HudLayout& hud, const ConstructionLayout& construction,
                      const MaskLayout& masks, const UiMockSpec& screen, UiTexCache& cache,
                      const std::vector<std::pair<sim::TypeId, bool>>* eligibility,
                      const HudCounters& counters, bool placement_open, bool demolish_mode,
                      bool paused, bool selected_house, const InfoPanelContent* info,
                      const formats::anlagen::AnlagenFile* anlagen, const MinimapOverlay* minimap) {
    assets::Rgba canvas;
    std::string error = draw_live_screen_rgba_into(
        canvas, w, h, hud, construction, masks, screen, cache, eligibility, counters,
        placement_open, demolish_mode, paused, selected_house, info, anlagen, minimap);
    if (!error.empty())
        return error;
    return canvas;
}

} // namespace anno::app
