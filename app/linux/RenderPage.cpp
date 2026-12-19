#include "../src/render/ColorFilter.hpp"

#include <mupdf/fitz.h>

#include <algorithm>
#include <charconv>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <optional>
#include <string_view>

namespace {

using Nighthawk::ColorFilter;
using Nighthawk::ReadingMode;

std::optional<ReadingMode> FindMode(std::string_view name) {
    for (int index = 0; index < static_cast<int>(ReadingMode::COUNT); ++index) {
        const auto mode = static_cast<ReadingMode>(index);
        const std::wstring_view label = Nighthawk::Profiles::GetProfile(mode)->name;
        if (std::ranges::equal(label, name)) {
            return mode;
        }
    }
    return std::nullopt;
}

void ApplyReadingMode(fz_context* ctx, fz_pixmap* page, ReadingMode mode) {
    if (mode == ReadingMode::Original) {
        return;
    }

    const auto* profile = Nighthawk::Profiles::GetProfile(mode);
    const int width = fz_pixmap_width(ctx, page);
    const int height = fz_pixmap_height(ctx, page);
    const int stride = fz_pixmap_stride(ctx, page);
    auto* samples = fz_pixmap_samples(ctx, page);

    // Use the same premultiplied BGRA layout as the Windows CPU renderer.
    auto* bgra = fz_new_pixmap(ctx, fz_device_bgr(ctx), width, height, nullptr, 1);
    const int bgraStride = fz_pixmap_stride(ctx, bgra);
    auto* converted = fz_pixmap_samples(ctx, bgra);
    for (int y = 0; y < height; ++y) {
        auto* rgb = samples + y * stride;
        auto* row = converted + y * bgraStride;
        for (int x = 0; x < width; ++x, rgb += 3, row += 4) {
            row[0] = rgb[2];
            row[1] = rgb[1];
            row[2] = rgb[0];
            row[3] = 255;
        }
    }

    ColorFilter::FilterBGRA(converted, width, height, bgraStride, profile, mode);
    for (int y = 0; y < height; ++y) {
        auto* rgb = samples + y * stride;
        const auto* row = converted + y * bgraStride;
        for (int x = 0; x < width; ++x, rgb += 3, row += 4) {
            rgb[0] = row[2];
            rgb[1] = row[1];
            rgb[2] = row[0];
        }
    }
    fz_drop_pixmap(ctx, bgra);
}

int RenderPage(const char* input, const char* output, int pageNumber, ReadingMode mode) {
    auto* ctx = fz_new_context(nullptr, nullptr, FZ_STORE_DEFAULT);
    if (!ctx) {
        std::fputs("Could not initialize MuPDF.\n", stderr);
        return 1;
    }

    fz_document* document = nullptr;
    fz_page* page = nullptr;
    fz_pixmap* pixmap = nullptr;
    int result = 1;
    fz_var(document);
    fz_var(page);
    fz_var(pixmap);
    fz_var(result);

    fz_try(ctx) {
        fz_register_document_handlers(ctx);
        document = fz_open_document(ctx, input);
        const int count = fz_count_pages(ctx, document);
        if (pageNumber > count) {
            fz_throw(ctx, FZ_ERROR_ARGUMENT, "Page %d is outside the document's %d pages.", pageNumber, count);
        }
        page = fz_load_page(ctx, document, pageNumber - 1);
        const auto bounds = fz_bound_page(ctx, page);
        const float pageSize = std::max(bounds.x1 - bounds.x0, bounds.y1 - bounds.y0);
        if (!std::isfinite(pageSize) || pageSize <= 0) {
            fz_throw(ctx, FZ_ERROR_ARGUMENT, "The page has invalid dimensions.");
        }

        // Limit raster memory and translate the page origin before scaling.
        constexpr float maxDimension = 1600;
        const float scale = maxDimension / pageSize;
        const fz_matrix transform = fz_concat(fz_translate(-bounds.x0, -bounds.y0), fz_scale(scale, scale));
        pixmap = fz_new_pixmap_from_page(ctx, page, transform, fz_device_rgb(ctx), 0);
        ApplyReadingMode(ctx, pixmap, mode);
        fz_save_pixmap_as_png(ctx, pixmap, output);
        result = 0;
    }
    fz_always(ctx) {
        fz_drop_pixmap(ctx, pixmap);
        fz_drop_page(ctx, page);
        fz_drop_document(ctx, document);
    }
    fz_catch(ctx) {
        std::fprintf(stderr, "Nighthawk: %s\n", fz_caught_message(ctx));
    }
    fz_drop_context(ctx);
    return result;
}

} // namespace

int main(int argc, char* argv[]) {
    if (argc != 5) {
        std::fputs("Usage: nighthawk-render INPUT.pdf PAGE READING_MODE OUTPUT.png\n", stderr);
        return 2;
    }

    const std::string_view pageArgument = argv[2];
    int pageNumber = 0;
    const auto [end, error] = std::from_chars(pageArgument.data(), pageArgument.data() + pageArgument.size(), pageNumber);
    const auto mode = FindMode(argv[3]);
    if (error != std::errc{} || end != pageArgument.data() + pageArgument.size() || pageNumber < 1 || !mode) {
        std::fputs("Use a positive page number and a reading mode such as 'Smart Invert' or 'Original'.\n", stderr);
        return 2;
    }

    std::error_code fileError;
    if (std::filesystem::exists(argv[4], fileError) || fileError) {
        std::fputs("Choose a new output file. Nighthawk will not overwrite an existing path.\n", stderr);
        return 2;
    }
    return RenderPage(argv[1], argv[4], pageNumber, *mode);
}
