#include "castling_validation_system.h"

CastlingMoveData CastlingValidation::castlingValidator(GameStateContextComponent& game_state_ctx)
{
	using enum CastlingData::Labels;
	using enum occupancyInfo::occupancy;
	using enum pieceInfo::piece;
	using enum CheckOrCheckmateBlock::eval_flags;
	using enum ExtractRayTypeInfo::ray_type;

	auto& [bl_rook_moved, br_rook_moved, wl_rook_moved, wr_rook_moved,
		   b_king_moved, w_king_moved,
		   b_castled_left, b_castled_right, w_castled_left, w_castled_right] 
		   = game_state_ctx.castling_data_ctx.castling_state_data;

	auto& [BOARD, MOVEMENT_DATA, _1, _2, _3] = game_state_ctx;

	//
	//bitmasks of selected positions
	const uint64_t PICKED_BIT_MASK	  =	(1ULL << MOVEMENT_DATA.picked_square_idx);
	const uint64_t PLACEMENT_BIT_MASK = (1ULL << MOVEMENT_DATA.placement_square_idx);

	//valid king move positions when castling
	constexpr uint64_t B_LEFT_CASTLE_POS  = 0x400000000000000;
	constexpr uint64_t B_RIGHT_CASTLE_POS = 0x4000000000000000;
	constexpr uint64_t W_LEFT_CASTLE_POS  = 0x4;
	constexpr uint64_t W_RIGHT_CASTLE_POS = 0x40;

	//early return if selected positions don't match where the king should move from and to
	auto& color = MOVEMENT_DATA.attacker_color;
	int king_color = white_king * (1 - color) + black_king * color;

	if ((PICKED_BIT_MASK & BOARD.pieces[king_color]) == 0ULL) //picked position
	{
		return {0Ull,{}};
	}

	constexpr uint64_t W_CASTLE_POS = W_LEFT_CASTLE_POS | W_RIGHT_CASTLE_POS;
	constexpr uint64_t B_CASTLE_POS = B_LEFT_CASTLE_POS | B_RIGHT_CASTLE_POS;

	uint64_t color_castle_pos = (W_CASTLE_POS & 0ULL-(uint64_t)(1 - color)) |
							    (B_CASTLE_POS & 0ULL-(uint64_t)color);

	if ((PLACEMENT_BIT_MASK & color_castle_pos) == 0ULL) //placed position
	{
		return {0Ull,{}};
	}

	//checking castling path clearance
	constexpr uint64_t BLACK_LEFT_CPATH  = 0x1f00000000000000;
	constexpr uint64_t BLACK_RIGHT_CPATH = 0xf000000000000000;
	constexpr uint64_t WHITE_LEFT_CPATH  = 0x1f;
	constexpr uint64_t WHITE_RIGHT_CPATH = 0xf0;

	static const uint64_t COMMON_PIECE_MASKS[2][2] = {
		{white, init_white_king_mask},
		{black, init_black_king_mask}
	};

	const uint64_t (&COMMON_COLOR_PIECES)[2] = COMMON_PIECE_MASKS[MOVEMENT_DATA.attacker_color];
	constexpr int _all = all;

	uint64_t COLOR_SEL_ROOK =
		(BOARD.pieces[white_rook] & 0ULL - (1 - color)) |
		(BOARD.pieces[black_rook] & 0ULL - (color));

	//
	const uint64_t BL_PLACED_PATH = 0ULL - (uint64_t)((BLACK_LEFT_CPATH  & PLACEMENT_BIT_MASK) > 0);
	const uint64_t BR_PLACED_PATH = 0ULL - (uint64_t)((BLACK_RIGHT_CPATH & PLACEMENT_BIT_MASK) > 0);
	const uint64_t WL_PLACED_PATH = 0ULL - (uint64_t)((WHITE_LEFT_CPATH  & PLACEMENT_BIT_MASK) > 0);
	const uint64_t WR_PLACED_PATH = 0ULL - (uint64_t)((WHITE_RIGHT_CPATH & PLACEMENT_BIT_MASK) > 0);

	uint64_t dude_wtf = init_black_left_rook_mask;
	
	COLOR_SEL_ROOK = COLOR_SEL_ROOK &
		((BL_PLACED_PATH & dude_wtf)  |
		(BR_PLACED_PATH & init_black_right_rook_mask) |
		(WL_PLACED_PATH & init_white_left_rook_mask)  |
		(WR_PLACED_PATH & init_white_right_rook_mask));

	const uint64_t COLOR_SEL_KING =
		(BOARD.pieces[white_king] & 0ULL - (1 - color)) |
		(BOARD.pieces[black_king] & 0ULL - (color));

	//check whether the path between is clear and contains a king and a rook at the ends
	const auto IF_PIECE_CPATH_FREE = [&BOARD, &COMMON_COLOR_PIECES, &_all, &COLOR_SEL_ROOK, &COLOR_SEL_KING](uint64_t init_rook_mask, uint64_t cpath)
	{
		constexpr int color = 0;
		constexpr int init_king_mask = 1;
		constexpr int all = 2;

		uint64_t PATH = (init_rook_mask											 & COLOR_SEL_ROOK) | // exact color rook on the path
						((COMMON_COLOR_PIECES)[init_king_mask]					 & COLOR_SEL_KING)  | // exact color king on the path
						((~(init_rook_mask | (COMMON_COLOR_PIECES)[init_king_mask]) & cpath) & BOARD.occupancy[_all]); // in between path free of all pieces

		const uint64_t ROOK_KING_SUM = (COMMON_COLOR_PIECES)[init_king_mask] + init_rook_mask; // sum of values for the king and the rook
		const uint64_t IF_PIECE_CPATH_FREE = 0ULL - (uint64_t)(PATH == ROOK_KING_SUM); // matching the sum to the sum of all potential pieces on the path
		return IF_PIECE_CPATH_FREE;
	};

	//cleared castling paths
	const uint64_t IF_BL_CPATH_FREE = IF_PIECE_CPATH_FREE((uint64_t)init_black_left_rook_mask,  BLACK_LEFT_CPATH);
	const uint64_t IF_BR_CPATH_FREE = IF_PIECE_CPATH_FREE((uint64_t)init_black_right_rook_mask, BLACK_RIGHT_CPATH);
	const uint64_t IF_WL_CPATH_FREE = IF_PIECE_CPATH_FREE((uint64_t)init_white_left_rook_mask,  WHITE_LEFT_CPATH);
	const uint64_t IF_WR_CPATH_FREE = IF_PIECE_CPATH_FREE((uint64_t)init_white_right_rook_mask, WHITE_RIGHT_CPATH);

	//if neither the rooks nor the kings have thus far moved
	uint64_t IF_BL_CPATH_ENABLED = IF_BL_CPATH_FREE & 0ULL-(uint64_t)(1 - bl_rook_moved) & 0ULL-(uint64_t)(1 - b_king_moved);
	uint64_t IF_BR_CPATH_ENABLED = IF_BR_CPATH_FREE & 0ULL-(uint64_t)(1 - br_rook_moved) & 0ULL-(uint64_t)(1 - b_king_moved);
	uint64_t IF_WL_CPATH_ENABLED = IF_WL_CPATH_FREE & 0ULL-(uint64_t)(1 - wl_rook_moved) & 0ULL-(uint64_t)(1 - w_king_moved);
	uint64_t IF_WR_CPATH_ENABLED = IF_WR_CPATH_FREE & 0ULL-(uint64_t)(1 - wr_rook_moved) & 0ULL-(uint64_t)(1 - w_king_moved);

	//if neither has thus far castled
	IF_BL_CPATH_ENABLED &= 0ULL-(uint64_t)(1 - b_castled_left);
	IF_BR_CPATH_ENABLED &= 0ULL-(uint64_t)(1 - b_castled_right);
	IF_WL_CPATH_ENABLED &= 0ULL-(uint64_t)(1 - w_castled_left);
	IF_WR_CPATH_ENABLED &= 0ULL-(uint64_t)(1 - w_castled_right);

	//find whether any part of the path is being attacked by the enemy piece
	//also find whether the king is under check
	constexpr uint64_t BLACK_LEFT_KPATH  = 0x1c00000000000000;
	constexpr uint64_t BLACK_RIGHT_KPATH = 0x7000000000000000;
	constexpr uint64_t WHITE_LEFT_KPATH  = 0x1c;
	constexpr uint64_t WHITE_RIGHT_KPATH = 0x70;

	const uint64_t IF_BLACK_LEFT_KPATH  = 0ULL-((BLACK_LEFT_KPATH  & PLACEMENT_BIT_MASK) > 0);
	const uint64_t IF_BLACK_RIGHT_KPATH = 0ULL-((BLACK_RIGHT_KPATH & PLACEMENT_BIT_MASK) > 0);
	const uint64_t IF_WHITE_LEFT_KPATH  = 0ULL-((WHITE_LEFT_KPATH  & PLACEMENT_BIT_MASK) > 0);
	const uint64_t IF_WHITE_RIGHT_KPATH = 0ULL-((WHITE_RIGHT_KPATH & PLACEMENT_BIT_MASK) > 0);

	uint64_t SEL_KPATH = (IF_BLACK_LEFT_KPATH  & BLACK_LEFT_KPATH)   |
						 (IF_BLACK_RIGHT_KPATH & BLACK_RIGHT_KPATH)  |
						 (IF_WHITE_LEFT_KPATH  & WHITE_LEFT_KPATH)   |
						 (IF_WHITE_RIGHT_KPATH & WHITE_RIGHT_KPATH);
	
	ExtractPathComponent sim_path_data{ {}, attack_ray };
	
	bool is_check = false;

	while (SEL_KPATH)
	{
		uint64_t processed_sq = (0ULL - SEL_KPATH) & SEL_KPATH; //lsb
		SEL_KPATH &= ~(processed_sq);

		is_check |= EvalCheckAndMateSystem::isCastlingSquareAttacked(game_state_ctx, std::countr_zero(processed_sq), sim_path_data, check);
	}

	uint64_t SEL_CPATH_ENABLED = 0ULL-((IF_BL_CPATH_ENABLED & PLACEMENT_BIT_MASK) > 0) |
								 0ULL-((IF_BR_CPATH_ENABLED & PLACEMENT_BIT_MASK) > 0) | 
								 0ULL-((IF_WL_CPATH_ENABLED & PLACEMENT_BIT_MASK) > 0) |
								 0ULL-((IF_WR_CPATH_ENABLED & PLACEMENT_BIT_MASK) > 0); 

	CastlingMoveData result{};

	//king placement
	result.king_placement =
		0ULL-(uint64_t)(1 - is_check) & //if king or path not in check
		SEL_CPATH_ENABLED &				//if checkmate not used and path clear
		PLACEMENT_BIT_MASK;				//placement mask for the king at a designated spot where castled kings go

	//rook placement relative to king
	result.rook_direction =
		(left  & (IF_BL_CPATH_ENABLED | IF_WL_CPATH_ENABLED)) |
		(right & (IF_BR_CPATH_ENABLED | IF_WR_CPATH_ENABLED));

	return result;
}