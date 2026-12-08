#pragma once
#include <cstdint>

struct SwitchTeamsComponent
{
	uint64_t allies{};
	uint64_t enemies{};
	uint64_t attacker_color{};
	uint64_t defender_color{};
};