#pragma once
#include <optional>
#include <string>
#include <string_view>

// Data topic: <site>/<area>/<node>/<sensor>/<metric> (see docs/topics.md)
struct Topic {
	std::string site;
	std::string area;
	std::string node;
	std::string sensor;
	std::string metric;

	bool operator==(const Topic&) const = default;
};

std::string series_key(const Topic& t);

struct NodeId {
	std::string site, area, node;
	bool operator==(const NodeId&) const = default;
};

// Returns std::nullopt unless the topic has exactly 5 non-empty levels
// consisting only of [a-z0-9_-]. Status topics (4 levels) are rejected.
std::optional<Topic> parse_topic(std::string_view topic);

// Status topic: <site>/<area>/<node>/status (exactly 4 levels, [a-z0-9_-])
std::optional<NodeId> parse_status_topic(std::string_view topic);
