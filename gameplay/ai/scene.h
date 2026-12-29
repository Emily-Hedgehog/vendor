#pragma once
#include <string_view>

namespace spirit {
// Only these scene categories reach the storyteller. Never forward object IDs.
enum class Motif { Quiet, Photo, Books, Papers, Door, Toolbox, Pipes, Light, Dark };

struct Scene {
    Motif focus = Motif::Quiet;
    bool flashlight = false;
};

inline Motif classify(std::string_view id) {
    auto has = [id](std::string_view part) { return id.find(part) != id.npos; };
    if (has("Photo")) return Motif::Photo;
    if (has("Books")) return Motif::Books;
    if (has("Papers")) return Motif::Papers;
    if (has("_Door_")) return Motif::Door;
    if (has("Toolbox")) return Motif::Toolbox;
    if (has("Pipes")) return Motif::Pipes;
    return Motif::Quiet;
}
} // namespace spirit
