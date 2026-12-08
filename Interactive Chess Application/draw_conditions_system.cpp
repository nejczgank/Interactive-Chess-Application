#include "draw_conditions_system.h"

void DrawConditionsSystem::fiftyMoveDraw(const GameStateContextComponent& game_state_ctx, DrawConditionsComponent& draw_conditions, FiftyMoveDrawComponent& fifty_move_draw_data)
{
	updateFiftyMoveDrawData(game_state_ctx, draw_conditions, fifty_move_draw_data);

	//designate a draw if both conditions have gone over 50 consecutive moves
	draw_conditions.fifty_move_draw = (fifty_move_draw_data.pawn_not_moved >= 50) &&
									  (fifty_move_draw_data.piece_not_captured >= 50);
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
	const int PREV_BOARD_COUNT = std::popcount(BOARD.occupancy[all]);
	const int CURR_BOARD_COUNT = std::popcount(fifty_move_draw_data.all_boards);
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

	const int WHITE_KNIGHT_COUNT = std::popcount(BOARD.pieces[white_knight]);
	const int WHITE_BISHOP_COUNT = std::popcount(BOARD.pieces[white_bishop]);

	const bool WHITE_VALID_SET = (WHITE_KNIGHT_COUNT + WHITE_BISHOP_COUNT) <= MAX_PIECE;

	const int BLACK_KNIGHT_COUNT = std::popcount(BOARD.pieces[black_knight]);
	const int BLACK_BISHOP_COUNT = std::popcount(BOARD.pieces[black_bishop]);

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

void DrawConditionsSystem::stalemateDraw(GameStateContextComponent& game_state_ctx, DrawConditionsComponent& draw_conditions, uint64_t valid_piece_placement)
{
	/*
	* this function checks whether a player is in stalemate, meaning they have no legal moves left
	* while their king isn't being attacked. For that requirement to be it is not always the case that the king must be the last piece remaining. 
	* Pinned pieces can also populate the board, while having nowhere to go, thus invoking a stalemate.
	*/
	
	using enum pieceInfo::piece;

	auto& [board, movement_data, _1, _2, _3] = game_state_ctx;

	//find whether the king has anywhere to move. if it does then there is no stalemate
	const bool CAN_KING_MOVE = EvalCheckAndMateSystem::canKingMove(game_state_ctx);
	
	BoardUpdatingSystem::updateBoards(game_state_ctx, valid_piece_placement); //update the board again because canKingMove() resets the move
	
	//exit early
	if (CAN_KING_MOVE)
	{
		return;
	}

	//to check for pinned pieces we remove each individual defender piece to see if it was pinned
	//once we find a non-pinned piece we can conclude that stalemate is invalid.
	SwitchTeamsComponent switch_teams_sim{};
	EvalCheckAndMateSystem::performSwitch(game_state_ctx, switch_teams_sim); //switch position because a stalemate must occur when the attacker moved the piece

	//copy all defenders pieces
	uint64_t ally_pieces = movement_data.allies;
	const int KING_COLOR = white_king * (1 - movement_data.attacker_color) + black_king * movement_data.attacker_color;
	ally_pieces &= ~(board.pieces[KING_COLOR]); // exclude the king from evaluated pieces
	uint64_t constexpr NO_MOVEMENT = 0ULL;
	int constexpr DISCOVERED_CHECK = 1;

	//cycle through each bit and consecutively remove them
	while (ally_pieces)
	{
		uint64_t curr_ally = (0ULL - ally_pieces) & ally_pieces; //lsb
		ally_pieces &= ~(curr_ally); //remove

		//find the defenders piece type and remove it from every board state encoding
		int ally_type = EvalCheckAndMateSystem::calcPickedPieceType(game_state_ctx, curr_ally);
		board.pieces[ally_type] &= ~(curr_ally); //remove curr from pieces
		board.occupancy[movement_data.attacker_color] &= ~(curr_ally); //remove curr from occupancy
 		movement_data.allies &= ~(curr_ally); //remove curr from allies

		//find whether having removed that piece outputs a discovered check
		int eval_check = EvalCheckAndMateSystem::checkmateHandler(game_state_ctx, NO_MOVEMENT);

		//place the piece's value back to all state encodings
		board.pieces[ally_type] |= curr_ally;
		board.occupancy[movement_data.attacker_color] |= curr_ally;
		movement_data.allies |= curr_ally;

		//a non-pinned piece exists, making stalemate invalid
		if (eval_check != DISCOVERED_CHECK)
		{
			//switch allies back to the current attacker in the main game loop
			EvalCheckAndMateSystem::performSwitch(game_state_ctx, switch_teams_sim);
			return;
		}
	}

	//switch allies back to the current attacker in the main game loop
	EvalCheckAndMateSystem::performSwitch(game_state_ctx, switch_teams_sim);

	//since no non-pinned piece existed stalemate evaluates to being true
	draw_conditions.stalemate = true;
}

void DrawConditionsSystem::threefoldRepetition()
{

}