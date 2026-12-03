#pragma once
#include <cstdint>

struct CastlingStateComponent
{
	bool black_left_rook_moved{};
	bool black_right_rook_moved{};
	bool white_left_rook_moved{};
	bool white_right_rook_moved{};
	bool black_king_moved{};
	bool white_king_moved{};
	bool black_castled_left{};
	bool black_castled_right{};
	bool white_castled_left{};
	bool white_castled_right{};
};

struct CastlingMoveData
{
	uint64_t king_placement{};
	bool rook_direction{};
};

//struct CastlingDataContext
//{
//	CastlingStateComponent& castling_state_data;
//	CastlingMoveData& castling_move_data;
//};