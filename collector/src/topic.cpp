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

bool valid_level(std::string_view s) {
	return !s.empty() && std::all_of(s.begin(), s.end(), [](char c) {
		return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_' ||
		       c == '-';
	});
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

std::optional<NodeId> parse_status_topic(std::string_view topic) {
	std::array<std::string_view, 4> lv{};
	std::size_t n = 0;
	for (;;) {
		if (n == lv.size()) {
			return std::nullopt; // more than 4 levels
		}
		const auto pos = topic.find('/');
		lv[n++] = topic.substr(0, pos);
		if (pos == std::string_view::npos) {
			break;
		}
		topic.remove_prefix(pos + 1);
	}
	if (n != 4 || lv[3] != "status") {
		return std::nullopt;
	}
	if (!valid_level(lv[0]) || !valid_level(lv[1]) || !valid_level(lv[2])) {
		return std::nullopt;
	}
	return NodeId{std::string(lv[0]), std::string(lv[1]), std::string(lv[2])};
}
