#pragma once

struct CastlingStateComponent
{
	bool black_left_rook_moved{};
	bool black_right_rook_moved{};
	bool white_left_rook_moved{};
	bool white_right_rook_moved{};
	bool black_king_moved{};
	bool white_king_moved{};
	bool black_castled{};
	bool white_castled{};
};