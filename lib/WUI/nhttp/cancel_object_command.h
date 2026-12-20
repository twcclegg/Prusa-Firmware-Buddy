/// @file
#pragma once

#include "status_page.h"

#include <http/types.h>

#include <array>
#include <cstdint>
#include <optional>
#include <string_view>

namespace nhttp::printer {

/// The "implementation" of PUT to /api/v1/job/<id>/objects/<object>.
///
/// Sets whether one object of a multi-object print is cancelled. The object is
/// addressed by its index, or by `current` for the one being printed right now
/// - which is what a remote watcher that just saw a part fail wants to say.
class CancelObjectCommand {
public:
    /// Outcome of talking to marlin, mapped onto a response by the caller.
    enum class Result {
        ok,
        /// Nothing is being printed, so there is nothing to cancel.
        not_printing,
        /// No such object in the running G-code, or `current` was addressed
        /// while the print is between objects.
        no_such_object,
    };

    /// \param object index of the object, or nullopt for `current`.
    CancelObjectCommand(std::optional<int> object, size_t content_length, bool can_keep_alive, bool json_errors);

    bool want_read() const { return true; }
    bool want_write() const { return false; }
    void step(std::string_view input, bool terminated_by_client, uint8_t *buffer, size_t buffer_size, handler::Step &out);

private:
    /// The JSON parser wants the whole body as one block, so it is gathered
    /// here first. Sized like the other command handlers, which share the space.
    static const constexpr size_t BUFFER_LEN = 100;

    std::array<uint8_t, BUFFER_LEN> buffer;
    size_t buffer_used = 0;
    size_t content_length;
    std::optional<int> object;
    bool can_keep_alive;
    bool json_errors;

    handler::StatusPage process();
    handler::StatusPage respond(Result result);

    /// Applies the change.
    ///
    /// Implementation note: this talks to marlin, so like the other command
    /// handlers it lives in a separate cpp file and is replaced in tests.
    Result apply(bool canceled);
};

} // namespace nhttp::printer
