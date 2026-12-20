/// @file
#include <nhttp/cancel_object_command.h>
#include <nhttp/handler.h>

#include <catch2/catch_test_macros.hpp>

#include <optional>
#include <string>
#include <string_view>
#include <vector>

using nhttp::handler::ConnectionState;
using nhttp::handler::Continue;
using nhttp::handler::StatusPage;
using nhttp::handler::Step;
using nhttp::printer::CancelObjectCommand;
using std::get_if;
using std::nullopt;
using std::optional;
using std::string_view;

namespace {

struct Applied {
    /// nullopt is `current`.
    optional<int> object;
    bool canceled;
    bool operator==(const Applied &) const = default;
};

std::vector<Applied> history;
CancelObjectCommand::Result next_result = CancelObjectCommand::Result::ok;

/// Drives the handler and renders the resulting page far enough to read its status.
std::string put(optional<int> object, string_view body) {
    history.clear();

    CancelObjectCommand command(object, body.size(), true, false);
    Step result = { 0, 0, Continue() };
    command.step(body, true, nullptr, 0, result);

    auto *state = get_if<ConnectionState>(&result.next);
    REQUIRE(state != nullptr);
    auto *page = get_if<StatusPage>(state);
    REQUIRE(page != nullptr);

    uint8_t buffer[512] = {};
    Step rendered = { 0, 0, Continue() };
    page->step("", true, buffer, sizeof buffer, rendered);
    return std::string(reinterpret_cast<const char *>(buffer), rendered.written);
}

bool is(const std::string &response, const char *status) {
    return response.find(status) != std::string::npos;
}

} // namespace

namespace nhttp::printer {

/*
 * In the real application this calls into marlin, which would be pain to deal
 * with in tests. So we have a separate implementation of it here.
 */
CancelObjectCommand::Result CancelObjectCommand::apply(bool canceled) {
    history.push_back(Applied { object, canceled });
    return next_result;
}

} // namespace nhttp::printer

TEST_CASE("Cancelling an object by index") {
    next_result = CancelObjectCommand::Result::ok;
    const auto response = put(2, "{\"canceled\": true}");

    REQUIRE(history == std::vector { Applied { 2, true } });
    REQUIRE(is(response, "204"));
}

TEST_CASE("Uncancelling an object by index") {
    next_result = CancelObjectCommand::Result::ok;
    put(0, "{\"canceled\": false}");

    REQUIRE(history == std::vector { Applied { 0, false } });
}

TEST_CASE("Addressing the current object") {
    next_result = CancelObjectCommand::Result::ok;
    const auto response = put(nullopt, "{\"canceled\": true}");

    REQUIRE(history == std::vector { Applied { nullopt, true } });
    REQUIRE(is(response, "204"));
}

TEST_CASE("Extra fields in the body are ignored") {
    next_result = CancelObjectCommand::Result::ok;
    put(1, "{\"nonsense\": 5, \"canceled\": true}");

    REQUIRE(history == std::vector { Applied { 1, true } });
}

TEST_CASE("A body without canceled is refused") {
    const auto response = put(1, "{\"object_index\": 1}");

    REQUIRE(history.empty());
    REQUIRE(is(response, "400"));
}

TEST_CASE("An empty body is refused") {
    const auto response = put(1, "");

    REQUIRE(history.empty());
    REQUIRE(is(response, "400"));
}

TEST_CASE("A quoted or non-boolean canceled is refused") {
    for (const auto *body : { "{\"canceled\": \"true\"}", "{\"canceled\": null}", "{\"canceled\": 1}", "{\"canceled\": {}}" }) {
        const auto response = put(1, body);

        REQUIRE(history.empty());
        REQUIRE(is(response, "400"));
    }
}

TEST_CASE("Malformed JSON is refused") {
    const auto response = put(1, "{\"canceled\":");

    REQUIRE(history.empty());
    REQUIRE(is(response, "400"));
}

TEST_CASE("Marlin's refusals are reported") {
    next_result = CancelObjectCommand::Result::not_printing;
    REQUIRE(is(put(1, "{\"canceled\": true}"), "409"));

    next_result = CancelObjectCommand::Result::no_such_object;
    REQUIRE(is(put(99, "{\"canceled\": true}"), "404"));
}
