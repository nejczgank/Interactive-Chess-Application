#pragma once

struct CastlingStateComponent
{
	bool left_black_rook_moved{};
	bool right_black_rook_moved{};
	bool left_white_rook_moved{};
	bool right_white_rook_moved{};
	bool black_king_moved{};
	bool white_king_moved{};
};