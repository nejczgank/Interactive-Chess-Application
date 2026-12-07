#pragma once
struct DrawConditionsComponent
{
	bool stalemate = 0;
	bool insufficient_material = 0;
	bool fifty_move_draw = 0;
	bool threefold_repetition = 0;

	bool any_draw = stalemate | insufficient_material | fifty_move_draw | threefold_repetition;
};

struct FiftyMoveDrawComponent
{
	int pawn_not_moved = 0;
	int piece_not_captured = 0;
	uint64_t pawn_board{};
	uint64_t all_boards{};
};