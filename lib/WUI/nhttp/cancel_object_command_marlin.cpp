/// @file
#include "cancel_object_command.h"

#include <feature/cancel_object/cancel_object.hpp>
#include <marlin_client.hpp>
#include <state/printer_state.hpp>

/*
 * This file contains the CancelObjectCommand method that directly talks to
 * marlin. This is a hack/trick to allow separation in testing.
 */

namespace nhttp::printer {

CancelObjectCommand::Result CancelObjectCommand::apply(bool canceled) {
    if (!printer_state::has_job()) {
        return Result::not_printing;
    }

    // `current` while between objects (a brim or a purge tower) addresses
    // nothing; current_object() is negative there.
    const int requested = object.value_or(buddy::cancel_object().current_object());

    const auto id = static_cast<buddy::CancelObject::ObjectID>(requested);
    if (id != requested || !buddy::cancel_object().is_object_cancellable(id) || id >= buddy::cancel_object().object_count()) {
        return Result::no_such_object;
    }

    marlin_client::set_object_cancelled(id, canceled);
    return Result::ok;
}

} // namespace nhttp::printer
