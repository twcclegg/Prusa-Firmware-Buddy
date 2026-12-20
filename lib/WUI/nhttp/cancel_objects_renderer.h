/// @file
#pragma once

#include <array>
#include <cstdint>

#include <segmented_json.h>

namespace nhttp::handler {

/// Progress of rendering the object listing.
///
/// Deliberately free of any marlin headers - this ends up in the handler
/// variant, which the HTTP server unit tests build without marlin.
class CancelObjectsState {
public:
    /// Longest object name the response can carry, including the terminator.
    ///
    /// Checked against the firmware's own limit where the names are read.
    static constexpr size_t max_name_length = 32;

    /// Index of the object rendered next; kept across resumes of a segmented response.
    int16_t iter = 0;

    /// Name of the object being rendered, copied out of marlin_vars.
    ///
    /// The name cannot be read straight into the response, because the renderer
    /// may be resumed in the middle of the field and the marlin lock must not
    /// be held across that.
    std::array<char, max_name_length> name {};
};

/// Renders the cancelable objects of the running job.
///
/// Objects are listed in the order the G-code declared them (`M486 S`), which
/// is the order the printer's own Cancel Object menu shows. `name` is an empty
/// string for an object the printer knows no name for - the G-code set none, or
/// its index is beyond the names the firmware keeps.
///
/// `current_object` is the object being printed right now, or -1 while the
/// printer is between objects (a brim or a purge tower, `M486 S-1`).
class CancelObjectsRenderer final : public json::JsonRenderer<CancelObjectsState> {
public:
    CancelObjectsRenderer()
        : JsonRenderer(CancelObjectsState {}) {}

    virtual json::JsonResult renderState(size_t resume_point, json::JsonOutput &output, CancelObjectsState &state) const override;
};

} // namespace nhttp::handler
