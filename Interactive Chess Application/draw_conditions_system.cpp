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

void DrawConditionsSystem::insufficientMaterialDraw(const GameStateContextComponent& game_state_ctx, DrawConditionsComponent& draw_conditions)
{
	using enum occupancyInfo::occupancy;
	using enum pieceInfo::piece;

	auto& [BOARD, MOVEMENT_DATA, _2, _3, _4] = game_state_ctx;
	auto& color = MOVEMENT_DATA.attacker_color;
	
	//check if only kings exist on the board
	uint64_t all_board = BOARD.occupancy[all];

	all_board ^= BOARD.pieces[white_king];
	all_board ^= BOARD.pieces[black_king];

	//if they are the only ones present the draw will be called irrespective of the following code
	const bool ONLY_KINGS = (all_board == 0ULL);
	
	//evaluate whether the exact amount of minor pieces allowed for insufficient material are present
	constexpr int MAX_PIECE = 1;

	const int WHITE_KNIGHT_COUNT = std::countr_one(BOARD.pieces[white_knight]);
	const int WHITE_BISHOP_COUNT = std::countr_one(BOARD.pieces[white_bishop]);

	const bool WHITE_VALID_SET = (WHITE_KNIGHT_COUNT + WHITE_BISHOP_COUNT) <= MAX_PIECE;

	const int BLACK_KNIGHT_COUNT = std::countr_one(BOARD.pieces[black_knight]);
	const int BLACK_BISHOP_COUNT = std::countr_one(BOARD.pieces[black_bishop]);

	const bool BLACK_VALID_SET = (BLACK_KNIGHT_COUNT + BLACK_BISHOP_COUNT) <= MAX_PIECE;

	const bool EXACT_MINOR_PIECE_AMOUNT = WHITE_VALID_SET + BLACK_VALID_SET;

	//inspect whether any other nonincluded pieces pollute the board
	all_board ^= BOARD.pieces[white_knight];
	all_board ^= BOARD.pieces[white_bishop];
	all_board ^= BOARD.pieces[black_knight];
	all_board ^= BOARD.pieces[black_bishop];

	const bool NO_LEFTOVER_PIECES = (all_board == 0ULL);

	//both sides:
	//only kings + optionally : {1 knight or 1 bishop}
	draw_conditions.insufficient_material = ONLY_KINGS + (EXACT_MINOR_PIECE_AMOUNT * NO_LEFTOVER_PIECES);
}