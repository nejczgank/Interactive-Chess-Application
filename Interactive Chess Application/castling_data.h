#pragma once
namespace CastlingData
{
	enum Labels : uint64_t
	{
		init_black_left_rook_mask  = 0x100000000000000ULL,
		init_black_right_rook_mask = 0x8000000000000000ULL,
		init_white_left_rook_mask  = 0x1ULL,
		init_white_right_rook_mask = 0x80ULL,
		init_black_king_mask       = 0x1000000000000000ULL,
		init_white_king_mask       = 0x10ULL,
		not_moved = false,
		moved = true,
		not_castled = false,
		castled = true,
		left = true,
		right = false
	};
}