#pragma once
#include <iostream>
#include <cstdint>
#include <bit>
#include "init_game_state.h"
#include "movement_data_component.h"
#include "occupancy_info.h"
#include "positional_eval_component.h"
#include "positional_eval_system.h"
#include "piece_info.h"
#include "en_passant_state_component.h"
#include "game_state_component.h"
#include "castling_data_component.h"
#include "castling_data.h"

class BoardUpdatingSystem {
public:
	static uint64_t movementValidation(MovementData&, uint64_t);
	static void updateBoards(GameStateContextComponent&, uint64_t);
	static void reverseMovement(GameStateContextComponent&, uint64_t);
	static CastlingStateComponent castlingPiecesMovement(GameStateContextComponent&);
	static void enactCastlingMove(GameStateContextComponent&);
	static void reverseCastlingMove(GameStateContextComponent&);
private:
	struct CastledDirComponent
	{
		bool B_JUST_CASTLED_LEFT{};
		bool B_JUST_CASTLED_RIGHT{};
		bool W_JUST_CASTLED_LEFT{};
		bool W_JUST_CASTLED_RIGHT{};
		uint64_t JUST_CASTLED_ROOK_MASK{};
	};

	static void clearPickedPieceHelper(InitGameState::Board&, MovementData&);
	static void clearOvertakenSquareHelper(InitGameState::Board&, MovementData&, PositionalEvalComponent&, uint64_t);
	static void clearPassantedPieceHelper(InitGameState::Board&, MovementData&, PositionalEvalComponent&, uint64_t);
	static void placeNewPieceHelper(InitGameState::Board&, MovementData&, uint64_t);
	static uint64_t enPassantPrecondition(MovementData&);
	static void enPassantDetectionHelper(const InitGameState::Board&, MovementData&);
	static inline CastledDirComponent updateCastledState(GameStateContextComponent& game_state_ctx);
};