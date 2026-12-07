#pragma once
#include <cstdint>
#include "draw_conditions_component.h"
#include "game_state_component.h"
#include "piece_info.h"
#include "occupancy_info.h"

class DrawConditionsSystem
{
public:
	static void fiftyMoveDraw(const GameStateContextComponent&, DrawConditionsComponent&, FiftyMoveDrawComponent&);
	static void setFiftyMoveDrawState(const GameStateContextComponent&, FiftyMoveDrawComponent&);
	static void insufficientMaterialDraw(const GameStateContextComponent&, DrawConditionsComponent&);
private:
	static void updateFiftyMoveDrawData(const GameStateContextComponent&, DrawConditionsComponent&, FiftyMoveDrawComponent&);
};