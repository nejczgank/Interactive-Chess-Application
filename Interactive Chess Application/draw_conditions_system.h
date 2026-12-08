#pragma once
#include <cstdint>
#include "draw_conditions_component.h"
#include "game_state_component.h"
#include "piece_info.h"
#include "occupancy_info.h"
#include "eval_check_and_mate_system.h"
#include "switch_teams_component.h"

class DrawConditionsSystem
{
public:
	static void fiftyMoveDraw(const GameStateContextComponent&, DrawConditionsComponent&, FiftyMoveDrawComponent&);
	static void setFiftyMoveDrawState(const GameStateContextComponent&, FiftyMoveDrawComponent&);
	static void insufficientMaterialDraw(const GameStateContextComponent&, DrawConditionsComponent&);
	static void stalemateDraw(GameStateContextComponent&, DrawConditionsComponent&, uint64_t);
	static void threefoldRepetition();
private:
	static void updateFiftyMoveDrawData(const GameStateContextComponent&, DrawConditionsComponent&, FiftyMoveDrawComponent&);
};