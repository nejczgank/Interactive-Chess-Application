#pragma once
namespace CastlingData
{
	enum Labels
	{
		init_black_left_rook_mask  = 0x100000000000000,
		init_black_right_rook_mask = 0x8000000000000000,
		init_white_left_rook_mask  = 0x1,
		init_white_right_rook_mask = 0x80,
		init_black_king_mask       = 0x1000000000000000,
		init_white_king_mask       = 0x10,
		not_moved = false,
		moved = true,
		not_castled = false,
		castled = true,
		left = true,
		right = false
	};
}