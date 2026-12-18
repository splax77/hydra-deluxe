// The Preview's layout and look as numbers: a struct mirroring Onyx's
// 3d-config.yml, shipped as assets/preview/3d-config.json. That file is the
// one source of these numbers (docs/adr/0008): the struct holds none of its
// own, so a PreviewConfig that was not loaded has zero numbers and Color's
// default colours, and a key the file lacks is an error, never a fallback. The
// camera, highway, light and timing values in that file reach the renderer from
// here, never from a literal in the draw code, so the port stays checkable
// against Onyx's file. A constant the file has no key for, such as the material
// specular or the playback speed in preview_renderer.cpp, stays in the draw
// code.
//
// Colours follow Onyx's `stackColor`: "#rrggbb" -> (r/255, g/255, b/255, 1).

#ifndef HYDRA_RENDER_PREVIEW_CONFIG_H
#define HYDRA_RENDER_PREVIEW_CONFIG_H

#include <string>
#include <string_view>

namespace hydra::render {

struct Color {
    float r = 1, g = 1, b = 1, a = 1;
};

struct Vec3 {
    float x = 0, y = 0, z = 0;
};

struct LightConfig {
    Vec3 position;
    Color ambient{};
    Color diffuse{};
    Color specular{};
};

// The highway's far end: the file's track.time.secs_future, held where only
// far_time reads it. load_preview_config sets the figure, and the free
// function far_time in highway_draw.h asks this class.
class FarEnd {
public:
    FarEnd() = default;
    explicit FarEnd(float secs_future) : secs_future_(secs_future) {}

    // The time at z_future with the playhead at now_s and the highway
    // stretched by speed.
    double far_time(double now_s, double speed) const { return now_s + speed * secs_future_; }

private:
    // Tests read the figure through this door (tests/doors/far_end_door.h).
    friend struct FarEndTestDoor;
    float secs_future_{};  // events this far ahead sit at z_future
};

struct PreviewConfig {
    struct View {
        Color background{};
        float track_fade_bottom{};
        float track_fade_top{};
        float height_width_ratio{};
        Vec3 camera_position{};
        float camera_rotate{};  // degrees down, around X
        float camera_fov{};     // degrees
        float camera_near{};
        float camera_far{};
    } view;

    struct Track {
        float y{};  // the floor
        float x_left{}, x_right{};  // the note area
        float z_past{}, z_now{}, z_future{};
        FarEnd far_end{};  // the file's secs_future; ask far_time
        Color color_normal{};
        Color color_solo{};
        Color railing_color{};
        float railing_x_width{};
        float railing_y_top{}, railing_y_bottom{};
        float beats_z_past{}, beats_z_future{};
        float targets_z_past{}, targets_z_future{};
        float targets_secs_light{};
        LightConfig light{};
    } track;

    struct Gems {
        Color color_hit{};
        float secs_fade{};
        LightConfig light{};  // relative to the gem's top centre
    } gems;

    // Onyx's text.time_box. Hydra draws the box in its own monospace font,
    // so the file's `font` key is not read; size and margin are.
    struct Text {
        float time_box_size{};
        float time_box_margin{};
    } text;

    // Hydra-only (not in Onyx's file).
    struct Hydra {
        int msaa{};  // mirrors Onyx's prefMSAA default
        Color sp_active_color{};
        float sp_active_darken{};
        // How dim a fill the path passed over draws, next to the taken one.
        float fill_offered_alpha{};
    } hydra;
};

// "#rrggbb" or "#rrggbbaa" -> Color; anything else returns opaque magenta.
Color parse_hex_color(std::string_view text);

// Parse the JSON form of 3d-config.yml. Every key the struct holds must be in
// the file with the right type (a number, a "#rrggbb" string, or an object):
// one that is absent or of another type throws std::runtime_error starting
// "3d-config.json: missing key " and naming the key's dotted path as the file
// spells it, for example "track.time.secs_future". Malformed JSON throws
// std::runtime_error too.
PreviewConfig load_preview_config(const std::string& json_text);

}  // namespace hydra::render

#endif  // HYDRA_RENDER_PREVIEW_CONFIG_H
