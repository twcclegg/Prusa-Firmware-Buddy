/// @file
#include <cancel_objects_renderer.h>

// Real implementation calls to marlin_vars, we mock it to not have to
// deal with it
namespace nhttp::handler {
json::JsonResult CancelObjectsRenderer::renderState(size_t resume_point, json::JsonOutput &output, CancelObjectsState &state) const {
    // empty on purpose
    return json::JsonResult::Complete;
}
} // namespace nhttp::handler
