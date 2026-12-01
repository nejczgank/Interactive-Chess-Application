#pragma once
#include <cstdint>
#include "game_state_component.h"
#include "castling_data.h"
#include "occupancy_info.h"
#include "piece_info.h"
#include "check_or_checkmate_block.h"
#include "eval_check_and_mate_system.h"
#include "extract_ray_type_info.h"

class CastlingValidation
{
public:
	static uint64_t validator(GameStateContextComponent&);
private:
};