/// @file
#include "cancel_objects_renderer.h"

#include <common/marlin_vars.hpp>
#include <feature/cancel_object/cancel_object.hpp>
#include <segmented_json_macros.h>

#include <span>
#include <type_traits>

namespace nhttp::handler {

using buddy::cancel_object;
using json::JsonOutput;
using json::JsonResult;

static_assert(std::is_same_v<decltype(CancelObjectsState::iter), buddy::CancelObject::ObjectID>);
static_assert(CancelObjectsState::max_name_length >= marlin_vars_t::CANCEL_OBJECT_NAME_LEN);

namespace {

    /// Copies the G-code name of the object into \p target, or empties it when there is none.
    void read_object_name(int16_t object, std::span<char> target) {
        target[0] = '\0';

        if (object < 0 || object >= int16_t(marlin_vars_t::CANCEL_OBJECTS_NAME_COUNT)) {
            return;
        }

        marlin_vars().cancel_object_names[object].copy_to(target.data(), target.size());
    }

} // namespace

JsonResult CancelObjectsRenderer::renderState(size_t resume_point, JsonOutput &output, CancelObjectsState &state) const {
    // The object count and the individual cancel flags are read one by one, so
    // a listing can come out slightly inconsistent if the print moves on while
    // it is being sent. Keeping it consistent would mean holding the marlin
    // lock across the whole chunked response; a client that cares re-reads.
    // clang-format off
    JSON_START;
    JSON_OBJ_START;
        JSON_FIELD_INT("object_count", cancel_object().object_count()) JSON_COMMA;
        JSON_FIELD_INT("current_object", cancel_object().current_object()) JSON_COMMA;
        JSON_FIELD_ARR("objects");
            while (state.iter < cancel_object().object_count()) {
                if (state.iter != 0) {
                    JSON_COMMA;
                }

                read_object_name(state.iter, state.name);

                JSON_OBJ_START;
                    JSON_FIELD_INT("id", state.iter) JSON_COMMA;
                    JSON_FIELD_STR("name", state.name.data()) JSON_COMMA;
                    JSON_FIELD_BOOL("canceled", cancel_object().is_object_cancelled(state.iter));
                JSON_OBJ_END;

                state.iter++;
            }
        JSON_ARR_END;
    JSON_OBJ_END;
    JSON_END;
    // clang-format on
}

} // namespace nhttp::handler
