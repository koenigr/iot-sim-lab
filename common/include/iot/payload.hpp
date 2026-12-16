// common/include/iot/payload.hpp
#pragma once
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace iot {

inline constexpr int PAYLOAD_VERSION = 1;

struct Payload {
	std::int64_t ts_ms{};
	double value{};
	std::string unit;
	std::uint64_t seq{};
};

[[nodiscard]] std::string to_json(const Payload& payload);

// Schema only: valid JSON, v == PAYLOAD_VERSION, fields present, types correct.
[[nodiscard]] std::optional<Payload> parse_payload(std::string_view json);

} // namespace iot
