#pragma once
struct DrawConditionsComponent
{
	bool stalemate = false;
	bool insufficient_material = false;
	bool fifty_move_draw = false;
	bool threefold_repetition = false;
	
	bool any_draw() const
	{
		return stalemate || insufficient_material || fifty_move_draw || threefold_repetition;
	}
	
};

struct FiftyMoveDrawComponent
{
	int pawn_not_moved = 0;
	int piece_not_captured = 0;
	uint64_t pawn_board{};
	uint64_t all_boards{};
};

struct InsufficientMaterialDraw
{
	
};