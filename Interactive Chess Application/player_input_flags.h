#pragma once
namespace PlayerInputFlags
{
	enum Label
	{
		MAX_FORMAT_LENGTH = 5,
		CASTLING_CHAR_LEN = 1,
		LETTER = 0,
		NUMBER = 1,
		MDASH_IDX = 2,
		CASTLING_CHAR_IDX = 3,
	};

	enum ValidationSquare
	{
		picked = 0,
		placed = 1
	};
};