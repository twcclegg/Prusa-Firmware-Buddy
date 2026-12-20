/// @file
#include "cancel_object_command.h"

#include "handler.h"
#include "json_parser.h"

#include <algorithm>
#include <cstring>

namespace nhttp::printer {

using namespace handler;
using http::Status;
using json::Event;
using json::Type;
using std::nullopt;
using std::optional;
using std::string_view;

CancelObjectCommand::CancelObjectCommand(optional<int> object, size_t content_length, bool can_keep_alive, bool json_errors)
    : content_length(content_length)
    , object(object)
    , can_keep_alive(can_keep_alive)
    , json_errors(json_errors) {
    memset(buffer.data(), 0, buffer.size());
}

void CancelObjectCommand::step(string_view input, bool terminated_by_client, uint8_t *, size_t, Step &out) {
    if (content_length > buffer.size()) {
        // Refuse early, without reading the body -> drop the connection too.
        out = Step { 0, 0, StatusPage(Status::PayloadTooLarge, StatusPage::CloseHandling::ErrorClose, json_errors) };
        return;
    }

    const size_t rest = content_length - buffer_used;
    const size_t to_read = std::min(input.size(), rest);

    memcpy(buffer.data() + buffer_used, input.data(), to_read);
    buffer_used += to_read;

    if (content_length > buffer_used) {
        // Still waiting for more data.
        if (terminated_by_client) {
            out = Step { to_read, 0, StatusPage(Status::BadRequest, StatusPage::CloseHandling::ErrorClose, json_errors, nullopt, "Truncated request") };
        } else {
            out = Step { to_read, 0, Continue() };
        }
        return;
    }

    out = Step { to_read, 0, process() };
}

StatusPage CancelObjectCommand::process() {
    const auto close_handling = can_keep_alive ? StatusPage::CloseHandling::KeepAlive : StatusPage::CloseHandling::Close;
    const auto bad_request = [&](const char *reason) {
        return StatusPage(Status::BadRequest, close_handling, json_errors, nullopt, reason);
    };

    if (buffer_used == 0) {
        return bad_request("Missing body");
    }

    optional<bool> canceled;
    bool canceled_malformed = false;

    const auto parse_result = parse_command(reinterpret_cast<char *>(buffer.data()), buffer_used, [&](const Event &event) {
        if (event.depth != 1 || !event.key.has_value() || event.key.value() != "canceled") {
            return;
        }

        // jsmn does not tell booleans apart from other primitives, and a
        // quoted "true" is a string. Neither is accepted - this decides
        // whether a part stops printing, so it is not the place to guess.
        if (event.type != Type::Primitive) {
            canceled_malformed = true;
            return;
        }

        const auto &value = event.value.value();
        if (value == "true") {
            canceled = true;
        } else if (value == "false") {
            canceled = false;
        } else {
            canceled_malformed = true;
        }
    });

    switch (parse_result) {
    case JsonParseResult::ErrMem:
        return StatusPage(Status::PayloadTooLarge, close_handling, json_errors, nullopt, "Too many JSON tokens");
    case JsonParseResult::ErrReq:
        return bad_request("Couldn't parse JSON");
    case JsonParseResult::Ok:
        break;
    }

    if (canceled_malformed) {
        return bad_request("Invalid canceled");
    }
    if (!canceled.has_value()) {
        return bad_request("Missing canceled");
    }

    return respond(apply(*canceled));
}

StatusPage CancelObjectCommand::respond(Result result) {
    const auto close_handling = can_keep_alive ? StatusPage::CloseHandling::KeepAlive : StatusPage::CloseHandling::Close;

    switch (result) {
    case Result::ok:
        return StatusPage(Status::NoContent, close_handling, json_errors);
    case Result::not_printing:
        return StatusPage(Status::Conflict, close_handling, json_errors, nullopt, "Not printing");
    case Result::no_such_object:
        return StatusPage(Status::NotFound, close_handling, json_errors, nullopt, "No such object");
    }

    return StatusPage(Status::InternalServerError, close_handling, json_errors, nullopt, "Invalid result");
}

} // namespace nhttp::printer
