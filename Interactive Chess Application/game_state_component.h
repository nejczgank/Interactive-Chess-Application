#pragma once
#include "init_game_state.h"
#include "movement_data_component.h"
#include "positional_eval_component.h"
#include "en_passant_state_component.h"
#include "castling_data_component.h"

struct GameStateContextComponent
{
	InitGameState::Board& board;
	MovementData& movement_data;
	PositionalEvalComponent& pos_eval_data; // intended for ai evaluation
	EnPassantStateComponent& en_passant_data;
	//CastlingStateComponent& track_castling_state;
	CastlingDataContext& castling_data_ctx;
};
