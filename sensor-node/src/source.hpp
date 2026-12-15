#pragma once
#include <optional>
#include <string>

struct Observation {
	double value;
	std::string unit; // already in collector units, e.g. "C"
};

class ObservationSource {
public:
	ObservationSource() = default;
	virtual ~ObservationSource() = default;
	ObservationSource(const ObservationSource&) = delete;
	ObservationSource& operator=(const ObservationSource&) = delete;
	ObservationSource(ObservationSource&&) = delete;
	ObservationSource& operator=(ObservationSource&&) = delete;

	[[nodiscard]] virtual std::optional<Observation> fetch() = 0;
};
