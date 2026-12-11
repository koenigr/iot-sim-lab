#include "topic.hpp"

#include <algorithm>
#include <array>
#include <cstddef>

namespace {
constexpr std::size_t kLevels = 5;

bool valid_name(std::string_view s) {
	const auto is_valid_char = [](char c) {
		return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-' ||
		       c == '_';
	};
	return !s.empty() && std::ranges::all_of(s, is_valid_char);
}
} // namespace

std::optional<Topic> parse_topic(std::string_view topic) {
	std::array<std::string_view, kLevels> parts{};
	std::size_t count = 0;
	std::size_t start = 0;
	while (true) {
		const std::size_t pos = topic.find('/', start);
		const std::string_view part = topic.substr(start, pos - start);
		if (count == kLevels || !valid_name(part)) {
			return std::nullopt;
		}
		parts.at(count++) = part;
		if (pos == std::string_view::npos) {
			break;
		}
		start = pos + 1;
	}
	if (count != kLevels) {
		return std::nullopt;
	}
	return Topic{std::string(parts[0]), std::string(parts[1]),
	             std::string(parts[2]), std::string(parts[3]),
	             std::string(parts[4])};
}

std::string series_key(const Topic& t) {
	return t.site + '/' + t.area + '/' + t.node + '/' + t.sensor + '/' +
	       t.metric;
}
