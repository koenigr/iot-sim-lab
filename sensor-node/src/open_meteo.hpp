#pragma once
#include <optional>
#include <string_view>

#include "sample.hpp"
#include "source.hpp"

namespace open_meteo {

// Parses the response of ...&current=temperature_2m.
// nullopt on invalid JSON, missing/null/non-numeric value or unit != "°C".
[[nodiscard]] std::optional<Observation> parse(std::string_view body);

// External data: truth = value, no anomaly. Timestamp is set by Publisher.
[[nodiscard]] Sample to_sample(const Observation& o);

} // namespace open_meteo
