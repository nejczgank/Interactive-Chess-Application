#include "draw_conditions_system.h"

void DrawConditionsSystem::fiftyMoveDraw(const GameStateContextComponent& game_state_ctx, DrawConditionsComponent& draw_conditions, FiftyMoveDrawComponent& fifty_move_draw_data)
{
	updateFiftyMoveDrawData(game_state_ctx, draw_conditions, fifty_move_draw_data);

	//designate a draw if both conditions have gone over 50 consecutive moves
	draw_conditions.fifty_move_draw = (fifty_move_draw_data.pawn_not_moved <= 50) &&
									  (fifty_move_draw_data.piece_not_captured <= 50);
}

void DrawConditionsSystem::updateFiftyMoveDrawData(const GameStateContextComponent& game_state_ctx, DrawConditionsComponent& draw_conditions, FiftyMoveDrawComponent& fifty_move_draw_data)
{
	using enum pieceInfo::piece;
	using enum occupancyInfo::occupancy;

	auto& [BOARD, MOVEMENT_DATA, _2, _3, _4] = game_state_ctx;
	auto& color = MOVEMENT_DATA.attacker_color;
	
	//obtain current pawn board state and compare to the one before a move was instantiated
	//to see whether a pawn has been moved and update the state
	const int PAWN_COLOR = white_pawn * (1 - color) + black_pawn * color;
	const uint64_t CURRENT_PAWNS = BOARD.pieces[PAWN_COLOR];

	const bool PAWN_MOVED = (CURRENT_PAWNS ^ fifty_move_draw_data.pawn_board) != 0ULL;

	fifty_move_draw_data.pawn_not_moved += (1 - PAWN_MOVED); //update
	fifty_move_draw_data.pawn_not_moved *= (1 - PAWN_MOVED); //reset state if pawn moved

	//count the number of pieces on the previous and current board
	//update state based on whether a piece has been captured or not
	const int PREV_BOARD_COUNT = std::countr_one(BOARD.occupancy[all]);
	const int CURR_BOARD_COUNT = std::countr_one(fifty_move_draw_data.all_boards);
	const bool  PIECE_CAPTURED = PREV_BOARD_COUNT != CURR_BOARD_COUNT;

	fifty_move_draw_data.piece_not_captured += (1 - PIECE_CAPTURED); //update
	fifty_move_draw_data.piece_not_captured *= (1 - PIECE_CAPTURED); //reset state if a piece was captured
}

void DrawConditionsSystem::setFiftyMoveDrawState(const GameStateContextComponent& game_state_ctx, FiftyMoveDrawComponent& fifty_move_draw_data)
{
	using enum pieceInfo::piece;
	using enum occupancyInfo::occupancy;

	auto& [BOARD, MOVEMENT_DATA, _2, _3, _4] = game_state_ctx;
	auto& color = MOVEMENT_DATA.attacker_color;

	const int PAWN_COLOR = white_pawn * (1 - color) + black_pawn * color;

	fifty_move_draw_data.pawn_board = BOARD.pieces[PAWN_COLOR];
	fifty_move_draw_data.all_boards = BOARD.occupancy[all];
}