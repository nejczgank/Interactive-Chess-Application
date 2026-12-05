#include "board_updating_system.h"

uint64_t BoardUpdatingSystem::movementValidation(MovementData& movement_data, uint64_t found_moves)
{
	/*
	* If where the player wants to place the square is among valid moves
	* for the selected piece, then those valid moves are returned.
	* Otherwise no valid moves are returned
	*/

	return found_moves & (1ULL << movement_data.placement_square_idx);
}

//void BoardUpdatingSystem::updateBoards(InitGameState::Board& board, MovementData& movement_data, PositionalEvalComponent& pos_eval_data, const uint64_t VALID_PIECE_PLACEMENT, EnPassantStateComponent& en_passant_data)
void BoardUpdatingSystem::updateBoards(GameStateContextComponent& game_state_ctx, uint64_t VALID_PIECE_PLACEMENT)
{
	/*
	* Handles piece placement or replacement once a move is enacted and validated
	* This is done by first clearing square where the picked piece resides, then the piece at the occupied square (if it exists!).
	* and lastly placing the picked piece at the desired location
	* **is also coupled with en-passant detection, and dynamically adjusts the clearing method based on whether or not
	*   en-passant occurred
	*/

	auto& [board, movement_data, pos_eval_data, en_passant_data, castling_data_ctx] = game_state_ctx;

	//collect transient en-passant state for possible move reversals
	//it doesn't make sense to un-compute en-passant
	en_passant_data.passant_mask = movement_data.passant_mask;
	en_passant_data.promoted_piece_type = movement_data.promoted_piece_type;
	en_passant_data.passant_used = movement_data.passant_used;
	
	using enum occupancyInfo::occupancy;
	using enum pieceInfo::piece;

	//check if a pawn just moved from it's initial position (a precondition to en-passant)
	int const PAWN_DOUBLE_MOVED = (enPassantPrecondition(movement_data) > 0);

	switch (PAWN_DOUBLE_MOVED)
	{
	case false:
	  case true:
		  //find the mask of where a pawn can en-passant to
		  enPassantDetectionHelper(board, movement_data);
		  break;
	}

	clearPickedPieceHelper(board, movement_data);

	//create a jump table for determining the cleaning methods for the overtaken piece
	//first one is generic, second is en-passant specific
	using board_clearing_type = void (*)(InitGameState::Board&, MovementData&, PositionalEvalComponent&, const uint64_t);

	static board_clearing_type jump_table[] = {
		&BoardUpdatingSystem::clearOvertakenSquareHelper,
		&BoardUpdatingSystem::clearPassantedPieceHelper
	};

	constexpr int NO_PIECE_FLAG = -1;
	//enPassantOccurrenceHelper(movement_data);

	//**mathematical expression for adjusting the placed piece
	const int PASSANT_USED = movement_data.passant_used;
	const int PLACED_TYPE = movement_data.placed_piece_type;

	//if no piece gets overtaken the -1 flag persists, otherwise it gets overwritten
	//prompting default (overtaking) behaviour
	movement_data.placed_piece_type = (1 - PASSANT_USED) * PLACED_TYPE;

	switch (movement_data.placed_piece_type)
	{	
		//no piece was blocking movement
		case NO_PIECE_FLAG:
			break;

		// 0 - regular clearing
		// 1 - en-passant clearing
		default:
			jump_table[movement_data.passant_used](board, movement_data, pos_eval_data, VALID_PIECE_PLACEMENT);
			break;
	}
	//reset passant mask
	movement_data.passant_used = 0;

	placeNewPieceHelper(board, movement_data, VALID_PIECE_PLACEMENT);

	//adjust all occupancy
	board.occupancy[all] = board.occupancy[white] | board.occupancy[black];

	//check whether current movement conditions affect castling state
	//adjust castling state accordingly
	//getCastlingState(game_state_ctx); //cannot stay here I think. because then it gets called when I simulate movements
}

void BoardUpdatingSystem::clearOvertakenSquareHelper(InitGameState::Board& board, MovementData& movement_data, PositionalEvalComponent& pos_eval_data, const uint64_t VALID_PIECE_PLACEMENT)
{
	/*
	* clears the overtaken square and calculates material count
	*/

	//passes the value of the overtaken piece to the AI system
	int const MATERIAL_COUNTS[] = { 1, 3, 3, 5, 9, 0 };
	int constexpr COLOR_CORRECTION = 6;

	//calculates the value of the capture
	int const own_material_count = movement_data.attacker_color * MATERIAL_COUNTS[movement_data.placed_piece_type % COLOR_CORRECTION];
	int const opposite_material_count = movement_data.defender_color * MATERIAL_COUNTS[movement_data.placed_piece_type % COLOR_CORRECTION];

	//it's important to do so since the AI will simulate board movement and captures, recursively accessing newer states
	PositionalEvalSystem::materialCount(pos_eval_data, own_material_count, opposite_material_count);

	//prepares the spot for the new piece to take hold on the board
	//**both occupancy and piece data
	board.occupancy[movement_data.defender_color] &= ~VALID_PIECE_PLACEMENT;
	board.pieces[movement_data.placed_piece_type] &= ~VALID_PIECE_PLACEMENT;

	//doing the same update for enemies inside movement_data. Used when dealing with check/checkmate
	movement_data.enemies &= ~(1ULL << movement_data.placement_square_idx);
}

void BoardUpdatingSystem::clearPassantedPieceHelper(InitGameState::Board& board, MovementData& movement_data, PositionalEvalComponent& pos_eval_data, const uint64_t VALID_PIECE_PLACEMENT)
{
	/*
	* adjusts overtaking the square when en-passant is enacted, because
	* where the picked piece is placed doesn't correspond to the area needed to be cleared.
	* mask clears the bottom black piece when white is attacking, and vice versa
	*/

	using enum occupancyInfo::occupancy;
	using enum pieceInfo::piece;

	constexpr int HORIZONTAL_MOVE = 8;

	const int IS_WHITE_ATTACKER = (movement_data.attacker_color == white);
	const int IS_BLACK_ATTACKER = (movement_data.attacker_color == black);

	const int DOWN = HORIZONTAL_MOVE * IS_WHITE_ATTACKER;
	const int UP   = HORIZONTAL_MOVE * IS_BLACK_ATTACKER;
	
	const uint64_t IF_DOWN = -(DOWN > 0);
	const uint64_t IF_UP   = -(UP > 0);

	const uint64_t SHIFTED_DOWN_MASK = VALID_PIECE_PLACEMENT >> DOWN;
	const uint64_t SHIFTED_UP_MASK   = VALID_PIECE_PLACEMENT << UP;

	const uint64_t CLEAR_PAWN_MASK = (IF_DOWN & SHIFTED_DOWN_MASK) | (IF_UP & SHIFTED_UP_MASK);

	//clear the spot where a pawn was en-passanted
	//**both occupancy and piece data
	board.occupancy[movement_data.defender_color] &= ~CLEAR_PAWN_MASK;

	//reach out for the exact piece type, that can be either a black or white pawn
	//**given that en-passant only functions between pawns
	const int PAWN_COLOR_IDX = (IS_WHITE_ATTACKER * black_pawn) + (IS_BLACK_ATTACKER * white_pawn);
	//board.pieces[movement_data.placed_piece_type] &= ~CLEAR_PAWN_MASK;
	board.pieces[PAWN_COLOR_IDX] &= ~CLEAR_PAWN_MASK;
}

void BoardUpdatingSystem::clearPickedPieceHelper(InitGameState::Board& board, MovementData& movement_data)
{
	/*
	* clears the spot where the defender piece lies so that the attacking piece can overwrite it
	*/

	//clearing the boards for the picked piece
	board.occupancy[movement_data.attacker_color] &= ~(1ULL << movement_data.picked_square_idx);

	//clearing the piece
	board.pieces[movement_data.picked_piece_type] &= ~(1ULL << movement_data.picked_square_idx);

	//doing the same update for allies inside movement_data. Used when dealing with check/checkmate
	movement_data.allies &= ~(1ULL << movement_data.picked_square_idx);
}

void BoardUpdatingSystem::placeNewPieceHelper(InitGameState::Board& board, MovementData& movement_data, const uint64_t VALID_PIECE_PLACEMENT)
{
	/*
	* places the picked piece down to a spot that is empty, but it can also
	* transform a pawn piece that got promoted
	*/

	//adjusting new occupancy
	board.occupancy[movement_data.attacker_color] |= VALID_PIECE_PLACEMENT;

	//doing the same update for allies inside movement_data. Used when dealing with check/checkmate
	movement_data.allies |= (1ULL << movement_data.placement_square_idx);

	//adjusting piece type, whether pawn promotion occurred
	const int SEL_PIECE_IDX = (movement_data.promoted_piece_type > 0); //0 - regular move, 1 - pawn promotion 
	uint64_t* regular_placement = &board.pieces[movement_data.picked_piece_type];
	uint64_t* pawn_promotion_placement = &board.pieces[movement_data.promoted_piece_type];
	uint64_t* board_selection[] = {regular_placement, pawn_promotion_placement};
	
	//placing the new piece
	*board_selection[SEL_PIECE_IDX] |= VALID_PIECE_PLACEMENT;
}

uint64_t BoardUpdatingSystem::enPassantPrecondition(MovementData& movement_data)
{
	/*
	* check whether any pawn used the double initial move, which could potentially validate an en-passant
	*/

	using enum pieceInfo::piece;
	
	//position eval
	constexpr uint64_t SECOND_FORWARD_SQUARE_ADJUST = 16;
	const uint64_t PICKED_BIT_MASK = (1ULL << movement_data.picked_square_idx);

	const uint64_t WHITE_DOUBLE_MOVE_MASK = (PICKED_BIT_MASK << SECOND_FORWARD_SQUARE_ADJUST);
	const uint64_t BLACK_DOUBLE_MOVE_MASK = (PICKED_BIT_MASK >> SECOND_FORWARD_SQUARE_ADJUST);

	const uint64_t PLACED_BIT_MASK = (1ULL << movement_data.placement_square_idx);

	const uint64_t IF_WHITE_DOUBLE_MOVED = -( (PLACED_BIT_MASK & WHITE_DOUBLE_MOVE_MASK) > 0);
	const uint64_t IF_BLACK_DOUBLE_MOVED = -( (PLACED_BIT_MASK & BLACK_DOUBLE_MOVE_MASK) > 0);

	const uint64_t IF_DOUBLE_MOVED = IF_WHITE_DOUBLE_MOVED | IF_BLACK_DOUBLE_MOVED;

	//piece eval
	const uint64_t IF_PIECE_IS_PAWN = -(movement_data.picked_piece_type == white_pawn |
										movement_data.picked_piece_type == black_pawn )
	;

	const uint64_t IF_PAWN_DOUBLE_MOVED = IF_PIECE_IS_PAWN & IF_DOUBLE_MOVED;

	//clean the passant mask state, to enforce one move availability
	movement_data.passant_mask = 0;

	return IF_PAWN_DOUBLE_MOVED;
}

void BoardUpdatingSystem::enPassantDetectionHelper(const InitGameState::Board& board, MovementData& movement_data)
{
	/*
	* checks whether the remaining conditions for en-passant can occur, and
	* if they can, the exact square gets saved as mask. This state persists.
	* Picked up by the movement validation, which determines the precise movement of the pawn
	*/

	using enum pieceInfo::piece;

	//if the position for the passant is available, mark that field
	constexpr int UP = 8;
	constexpr int DOWN = 8;
	const uint64_t PLACED_BIT_MASK = 1ULL << movement_data.placement_square_idx;

	//adjusted mask where the attacking pawn may move
	const uint64_t ADJUST_TO_WHITE_PASSANT_MASK = PLACED_BIT_MASK << UP;
	const uint64_t ADJUST_TO_BLACK_PASSANT_MASK = PLACED_BIT_MASK >> DOWN;
	
	//check the perspective of the piece that just moved if the next move has the possibility of an en-passant
	constexpr int SIDE = 1;

	const uint64_t IF_WHITE_PAWN_LEFT  = -(int64_t)( ( (PLACED_BIT_MASK >> SIDE) & board.pieces[white_pawn]) > 0);
	const uint64_t IF_WHITE_PAWN_RIGHT = -(int64_t)( ( (PLACED_BIT_MASK << SIDE) & board.pieces[white_pawn]) > 0);
	const uint64_t IF_BLACK_PAWN_LEFT  = -(int64_t)( ( (PLACED_BIT_MASK >> SIDE) & board.pieces[black_pawn]) > 0);
	const uint64_t IF_BLACK_PAWN_RIGHT = -(int64_t)( ( (PLACED_BIT_MASK << SIDE) & board.pieces[black_pawn]) > 0);

	const uint64_t IF_NEXT_TO_WHITE_PAWN = IF_WHITE_PAWN_LEFT | IF_WHITE_PAWN_RIGHT;
	const uint64_t IF_NEXT_TO_BLACK_PAWN = IF_BLACK_PAWN_LEFT | IF_BLACK_PAWN_RIGHT;

	const uint64_t WHITE_PASSANT_MASK = IF_NEXT_TO_WHITE_PAWN & ADJUST_TO_WHITE_PASSANT_MASK;
	const uint64_t BLACK_PASSANT_MASK = IF_NEXT_TO_BLACK_PAWN & ADJUST_TO_BLACK_PASSANT_MASK;

	movement_data.passant_mask = WHITE_PASSANT_MASK | BLACK_PASSANT_MASK;
}

void BoardUpdatingSystem::reverseMovement(GameStateContextComponent& game_state_ctx, uint64_t VALID_PIECE_PLACEMENT)
{
	/*
	* Reverts the board and movement data back to the state prior to updateBoards.
	* Handles bitboard placement resets, piece restorations (normal + en-passant),
	* promotion rollbacks, and positional evaluation updates.
	*/

	auto& [board, movement_data, pos_eval_data, en_passant_data, track_castling_state] = game_state_ctx;

	using enum occupancyInfo::occupancy;
	using enum pieceInfo::piece;

	constexpr int HORIZONTAL_MOVE = 8;
	constexpr int NO_PIECE_FLAG = -1;

	const uint64_t PICKED_BIT_MASK = (1ULL << movement_data.picked_square_idx);
	const uint64_t PLACED_BIT_MASK = (1ULL << movement_data.placement_square_idx);

	// -------------------------------------------------------------------
	// 1. REVERT ATTACKING PIECE (Movement & Promotion Rollback)
	// -------------------------------------------------------------------
	const int HAS_PROMOTED = (en_passant_data.promoted_piece_type > 0);

	// Clear the destination square for attacker
	board.occupancy[movement_data.attacker_color] &= ~PLACED_BIT_MASK;

	if (HAS_PROMOTED)
	{
		// Remove the promoted piece from placement square, restore pawn to picked square
		board.pieces[en_passant_data.promoted_piece_type] &= ~PLACED_BIT_MASK;
		board.pieces[movement_data.picked_piece_type] |= PICKED_BIT_MASK;
	}
	else
	{
		// Clear piece from placement square, restore to picked square
		board.pieces[movement_data.picked_piece_type] &= ~PLACED_BIT_MASK;
		board.pieces[movement_data.picked_piece_type] |= PICKED_BIT_MASK;
	}

	// Restore attacker occupancy on picked square
	board.occupancy[movement_data.attacker_color] |= PICKED_BIT_MASK;

	// Update allies tracking mask in movement_data
	movement_data.allies &= ~PLACED_BIT_MASK;
	movement_data.allies |= PICKED_BIT_MASK;


	// -------------------------------------------------------------------
	// 2. REVERT OVERTAKEN PIECE (Standard Captures & En-Passant)
	// -------------------------------------------------------------------
	if (en_passant_data.passant_used)
	{
		// En-passant pawn sits 1 rank behind/ahead of the destination placement square
		const int IS_WHITE_ATTACKER = (movement_data.attacker_color == white);
		const int IS_BLACK_ATTACKER = (movement_data.attacker_color == black);

		const int DOWN = HORIZONTAL_MOVE * IS_WHITE_ATTACKER;
		const int UP = HORIZONTAL_MOVE * IS_BLACK_ATTACKER;

		const uint64_t IF_DOWN = -(DOWN > 0);
		const uint64_t IF_UP = -(UP > 0);

		const uint64_t SHIFTED_DOWN_MASK = VALID_PIECE_PLACEMENT >> DOWN;
		const uint64_t SHIFTED_UP_MASK = VALID_PIECE_PLACEMENT << UP;

		const uint64_t RESTORE_PAWN_MASK = (IF_DOWN & SHIFTED_DOWN_MASK) | (IF_UP & SHIFTED_UP_MASK);

		const int PAWN_COLOR_IDX = (IS_WHITE_ATTACKER * black_pawn) + (IS_BLACK_ATTACKER * white_pawn);

		// Restore defender occupancy and pawn piece bit
		board.occupancy[movement_data.defender_color] |= RESTORE_PAWN_MASK;
		board.pieces[PAWN_COLOR_IDX] |= RESTORE_PAWN_MASK;
	}
	else if (movement_data.placed_piece_type != NO_PIECE_FLAG)
	{
		// Standard capture restoration
		board.occupancy[movement_data.defender_color] |= VALID_PIECE_PLACEMENT;
		board.pieces[movement_data.placed_piece_type] |= VALID_PIECE_PLACEMENT;

		// Restore enemy mask inside movement_data
		movement_data.enemies |= PLACED_BIT_MASK;

		// Revert material score calculation
		int const MATERIAL_COUNTS[] = { 1, 3, 3, 5, 9, 0 };
		int constexpr COLOR_CORRECTION = 6;

		int const own_material_count = movement_data.attacker_color * MATERIAL_COUNTS[movement_data.placed_piece_type % COLOR_CORRECTION];
		int const opposite_material_count = movement_data.defender_color * MATERIAL_COUNTS[movement_data.placed_piece_type % COLOR_CORRECTION];

		// Subtracting material counts reverses the evaluation change
		PositionalEvalSystem::materialCount(pos_eval_data, -own_material_count, -opposite_material_count);
	}

	// -------------------------------------------------------------------
	// 3. RESTORE TRANSIENT STATE & TOTAL OCCUPANCY
	// -------------------------------------------------------------------
	movement_data.passant_mask = en_passant_data.passant_mask;
	movement_data.passant_used = en_passant_data.passant_used;
	movement_data.promoted_piece_type = en_passant_data.promoted_piece_type;

	// Re-sync all occupancy bitboards
	board.occupancy[all] = board.occupancy[white] | board.occupancy[black];
}

CastlingStateComponent BoardUpdatingSystem::castlingPiecesMovement(GameStateContextComponent& game_state_ctx)
{
	using enum CastlingData::Labels;

	auto& [black_left_rook_moved, black_right_rook_moved, white_left_rook_moved, white_right_rook_moved,
		black_king_moved, white_king_moved,
		black_castled_left, black_castled_right, white_castled_left, white_castled_right]
		= game_state_ctx.castling_data_ctx.castling_state_data;

	auto& movement_data = game_state_ctx.movement_data;

	const uint64_t BIT = (1ULL << movement_data.picked_square_idx);

	black_left_rook_moved  |= ((BIT & init_black_left_rook_mask)  != 0ULL);
	black_right_rook_moved |= ((BIT & init_black_right_rook_mask) != 0ULL);
	white_left_rook_moved  |= ((BIT & init_white_left_rook_mask)  != 0ULL);
	white_right_rook_moved |= ((BIT & init_white_right_rook_mask) != 0ULL);
	black_king_moved	   |= ((BIT & init_black_king_mask)		  != 0ULL);
	white_king_moved	   |= ((BIT & init_white_king_mask)		  != 0ULL);

	return game_state_ctx.castling_data_ctx.castling_state_data;
}

void BoardUpdatingSystem::enactCastlingMove(GameStateContextComponent& game_state_ctx)
{
	using enum pieceInfo::piece;
	using enum CastlingData::Labels;

	auto& [black_left_rook_moved, black_right_rook_moved, white_left_rook_moved, white_right_rook_moved,
		black_king_moved, white_king_moved,
		black_castled_left, black_castled_right, white_castled_left, white_castled_right]
		= game_state_ctx.castling_data_ctx.castling_state_data;

	auto& [king_placement, rook_direction]
		= game_state_ctx.castling_data_ctx.castling_move_data;

	auto& [BOARD, MOVEMENT_DATA, _1, _2, _3] = game_state_ctx;

	auto& color = MOVEMENT_DATA.attacker_color;

	//clear current king position
	const int KING_COLOR = white_king * (1 - color) + black_king * color;
	BOARD.occupancy[color]   &= ~(BOARD.pieces[KING_COLOR]);
	BOARD.pieces[KING_COLOR] = 0ULL;
	
	//place the king to it's castled spot
	BOARD.occupancy[color]   |= king_placement;
	BOARD.pieces[KING_COLOR] |= king_placement;

	//adjust position of the rook
	//right - 0
	//left  - 1
	const uint64_t ROOK_PLACED_RIGHT  = king_placement << 1; //k (R)
	const uint64_t ROOK_PLACED_LEFT = king_placement >> 1; //(R) k
	const uint64_t SEL_ROOK_POS =
		(ROOK_PLACED_RIGHT & (0ULL - (uint64_t)(rook_direction))) |
		(ROOK_PLACED_LEFT  & (0ULL - (uint64_t)(1 - rook_direction)));

	const int ROOK_COLOR = white_rook * (1 - color) + black_rook * color;

	//
	//const bool B_JUST_CASTLED_LEFT = rook_direction * color;
	//const bool B_JUST_CASTLED_RIGHT = (1 - rook_direction) * color;
	//const bool W_JUST_CASTLED_LEFT = rook_direction * (1 - color);
	//const bool W_JUST_CASTLED_RIGHT = (1 - rook_direction) * (1 - color);

	////clear the initial rook
	//const uint64_t IF_B_JUST_CASTLED_LEFT  = 0ULL - (uint64_t)B_JUST_CASTLED_LEFT;
	//const uint64_t IF_B_JUST_CASTLED_RIGHT = 0ULL - (uint64_t)B_JUST_CASTLED_RIGHT;
	//const uint64_t IF_W_JUST_CASTLED_LEFT  = 0ULL - (uint64_t)W_JUST_CASTLED_LEFT;
	//const uint64_t IF_W_JUST_CASTLED_RIGHT = 0ULL - (uint64_t)W_JUST_CASTLED_RIGHT;

	//const uint64_t IF_BLACK_CASTLED_LEFT  = 0ULL - (uint64_t)(1 - black_castled_left);
	//const uint64_t IF_BLACK_CASTLED_RIGHT = 0ULL - (uint64_t)(1 - black_castled_right);
	//const uint64_t IF_WHITE_CASTLED_LEFT  = 0ULL - (uint64_t)(1 - white_castled_left);
	//const uint64_t IF_WHITE_CASTLED_RIGHT = 0ULL - (uint64_t)(1 - white_castled_right);

	//const uint64_t JUST_CASTLED_ROOK_MASK =
	//  ~((IF_B_JUST_CASTLED_LEFT  & IF_BLACK_CASTLED_LEFT  & init_black_left_rook_mask)  |
	//	(IF_B_JUST_CASTLED_RIGHT & IF_BLACK_CASTLED_RIGHT & init_black_right_rook_mask) |
	//	(IF_W_JUST_CASTLED_LEFT  & IF_WHITE_CASTLED_LEFT  & init_white_left_rook_mask)  |
	//	(IF_W_JUST_CASTLED_RIGHT & IF_WHITE_CASTLED_RIGHT & init_white_right_rook_mask));

	CastledDirComponent castled_state_data = updateCastledState(game_state_ctx);
	auto& [B_JUST_CASTLED_LEFT, B_JUST_CASTLED_RIGHT, W_JUST_CASTLED_LEFT, W_JUST_CASTLED_RIGHT, JUST_CASTLED_ROOK_MASK] = castled_state_data;

	//set castling state
	black_castled_left  |= B_JUST_CASTLED_LEFT;
	black_castled_right |= B_JUST_CASTLED_RIGHT;
	white_castled_left  |= W_JUST_CASTLED_LEFT;
	white_castled_right |= W_JUST_CASTLED_RIGHT;

	//clear the rook
	BOARD.occupancy[color] &= JUST_CASTLED_ROOK_MASK;
	BOARD.pieces[ROOK_COLOR] &= JUST_CASTLED_ROOK_MASK;

	//place the rook
	BOARD.occupancy[color] |= SEL_ROOK_POS;
	BOARD.pieces[ROOK_COLOR] |= SEL_ROOK_POS;
}

inline BoardUpdatingSystem::CastledDirComponent BoardUpdatingSystem::updateCastledState(GameStateContextComponent& game_state_ctx)
{
	using enum CastlingData::Labels;

	auto& [_1, rook_direction] = game_state_ctx.castling_data_ctx.castling_move_data;
	auto& [_2, MOVEMENT_DATA, _3, _4, _5] = game_state_ctx;
	auto& color = MOVEMENT_DATA.attacker_color;
	auto& [_6, _7, _8, _9, _10, _11, black_castled_left, black_castled_right, white_castled_left, white_castled_right] = game_state_ctx.castling_data_ctx.castling_state_data;

	const bool B_JUST_CASTLED_LEFT = rook_direction * color;
	const bool B_JUST_CASTLED_RIGHT = (1 - rook_direction) * color;
	const bool W_JUST_CASTLED_LEFT = rook_direction * (1 - color);
	const bool W_JUST_CASTLED_RIGHT = (1 - rook_direction) * (1 - color);

	//clear the initial rook
	const uint64_t IF_B_JUST_CASTLED_LEFT  = 0ULL - (uint64_t)B_JUST_CASTLED_LEFT;
	const uint64_t IF_B_JUST_CASTLED_RIGHT = 0ULL - (uint64_t)B_JUST_CASTLED_RIGHT;
	const uint64_t IF_W_JUST_CASTLED_LEFT  = 0ULL - (uint64_t)W_JUST_CASTLED_LEFT;
	const uint64_t IF_W_JUST_CASTLED_RIGHT = 0ULL - (uint64_t)W_JUST_CASTLED_RIGHT;

	const uint64_t IF_BLACK_CASTLED_LEFT  = 0ULL - (uint64_t)(1 - black_castled_left);
	const uint64_t IF_BLACK_CASTLED_RIGHT = 0ULL - (uint64_t)(1 - black_castled_right);
	const uint64_t IF_WHITE_CASTLED_LEFT  = 0ULL - (uint64_t)(1 - white_castled_left);
	const uint64_t IF_WHITE_CASTLED_RIGHT = 0ULL - (uint64_t)(1 - white_castled_right);

	const uint64_t JUST_CASTLED_ROOK_MASK =
		~((IF_B_JUST_CASTLED_LEFT  & IF_BLACK_CASTLED_LEFT  & init_black_left_rook_mask)  |
		  (IF_B_JUST_CASTLED_RIGHT & IF_BLACK_CASTLED_RIGHT & init_black_right_rook_mask) |
		  (IF_W_JUST_CASTLED_LEFT  & IF_WHITE_CASTLED_LEFT  & init_white_left_rook_mask)  |
		  (IF_W_JUST_CASTLED_RIGHT & IF_WHITE_CASTLED_RIGHT & init_white_right_rook_mask));

	return {
		B_JUST_CASTLED_LEFT,
		B_JUST_CASTLED_RIGHT,
		W_JUST_CASTLED_LEFT,
		W_JUST_CASTLED_RIGHT,
		JUST_CASTLED_ROOK_MASK
	};
}

void BoardUpdatingSystem::reverseCastlingMove(GameStateContextComponent& game_state_ctx)
{
	//oof I think that I cannot just simply copy paste previous solutions because they require me to adjust movement updating code

	using enum pieceInfo::piece;
	using enum CastlingData::Labels;

	auto& [black_left_rook_moved, black_right_rook_moved, white_left_rook_moved, white_right_rook_moved,
		black_king_moved, white_king_moved,
		black_castled_left, black_castled_right, white_castled_left, white_castled_right]
		= game_state_ctx.castling_data_ctx.castling_state_data;

	auto& [king_placement, rook_direction]
		= game_state_ctx.castling_data_ctx.castling_move_data;

	auto& [BOARD, MOVEMENT_DATA, _1, _2, _3] = game_state_ctx;

	auto& color = MOVEMENT_DATA.attacker_color;

	//find the color idx of the allied king and rook
	const int KING_COLOR = white_king * (1 - color) + black_king * color;
	const int ROOK_COLOR = white_rook * (1 - color) + black_rook * color;
	
	//clear current rook
	//offset 1 to the right or left from the king, depending on which side the king moved off to
	//left  - 1 
	//right - 0
	const uint64_t DIR_ROOK_OFFSET =
		((0ULL - (uint64_t)(rook_direction))	  & (BOARD.pieces[KING_COLOR] << 1)) |
		((0ULL - (uint64_t)(1 - rook_direction))) & (BOARD.pieces[KING_COLOR] >> 1);
		
	BOARD.occupancy[color]   &= ~(DIR_ROOK_OFFSET);
	BOARD.pieces[ROOK_COLOR] &= ~(DIR_ROOK_OFFSET);
	
	//place the rook back to its initial spot
	const uint64_t ROOK_RESET_POS =
		((0ULL - (uint64_t)(black_castled_left))  & init_black_left_rook_mask) |
		((0ULL - (uint64_t)(black_castled_right)) & init_black_right_rook_mask) |
		((0ULL - (uint64_t)(white_castled_left))  & init_white_left_rook_mask) |
		((0ULL - (uint64_t)(white_castled_right)) & init_white_right_rook_mask);

	BOARD.pieces[ROOK_COLOR] |= ROOK_RESET_POS;

	//clear current king
	BOARD.occupancy[color] &= ~(BOARD.pieces[KING_COLOR]);
	BOARD.pieces[KING_COLOR] = 0ULL;

	//place king back to its initial spot
	const uint64_t KING_RESET_POS =
		((0ULL - (uint64_t)(1 - color)) & init_white_king_mask) |
		((0ULL - (uint64_t)(color)		& init_black_king_mask));
	
	BOARD.occupancy[color] |= KING_RESET_POS;
	BOARD.pieces[KING_COLOR] |= KING_RESET_POS;

	//reset x piece moved state
	//^ here you have to be specific about which piece has been moved due to earlier castles
	//actually I don't think that this segment is even necessary to begin with since the update matters,
	//only when you are accounting 
	//rooks
	//black_left_rook_moved = 0ULL;
	//black_right_rook_moved = 0ULL;
	//white_left_rook_moved = 0ULL;
	//white_right_rook_moved = 0ULL;
	////kings
	//black_king_moved = 0ULL;
	//white_king_moved = 0ULL;

	//reset castling state
	//you also need to be specific here and you cannot just blindly reset all states
	
	//you find these out based on whether the designated color king and rook just moved
	//if zero so far and if this thing gets updated right now
	CastledDirComponent castled_state_data = updateCastledState(game_state_ctx);
	auto& [B_JUST_CASTLED_LEFT, B_JUST_CASTLED_RIGHT, W_JUST_CASTLED_LEFT, W_JUST_CASTLED_RIGHT, _4] = castled_state_data;

	const bool RESET_BL_CASTLE = B_JUST_CASTLED_LEFT  * (1 - black_castled_left);
	const bool RESET_BR_CASTLE = B_JUST_CASTLED_RIGHT * (1 - black_castled_right);
	const bool RESET_WL_CASTLE = W_JUST_CASTLED_LEFT  * (1 - white_castled_left);
	const bool RESET_WR_CASTLE = W_JUST_CASTLED_RIGHT * (1 - white_castled_right);

	black_castled_left  = RESET_BL_CASTLE;
	black_castled_right = RESET_BR_CASTLE;
	white_castled_left  = RESET_WL_CASTLE;
	white_castled_right = RESET_WR_CASTLE;
}