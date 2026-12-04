#include "player_input.h"

using enum PlayerInputFlags::Label;

PlayerInput::ValidatedDataComponent PlayerInput::moveHandling() {

	auto [_1, picked_square, placement_square, is_castling] = getInput();
	
	return { convertToSquareIndex(picked_square), convertToSquareIndex(placement_square), is_castling };
}

 void PlayerInput::outOfScope() {
	 std::cout << "invalid move. placement outside of scope. Try again\n";
	 return;
 }

PlayerInput::ValidationComponent PlayerInput::getInput() {
	
	std::string format{};
	ValidationComponent result{};

	do
	{
		std::cout << "make a move (sq1-sq2): ";
		std::getline(std::cin, format);
		result = validateInput(format);

	} while (!result.is_valid);

	return { result.is_valid, result.picked_square, result.placement_square, result.is_castling };
}

PlayerInput::ValidationComponent PlayerInput::validateInput(std::string &format) {

	using enum PlayerInputFlags::ValidationSquare;

	std::string picked_square{};
	std::string placement_square{};
	bool is_castling = 0;

	//redo input if the entry is empty
	if (format.empty()) {
		std::cout << "invalid format. Piece movement must be inserted. Try again\n";
		return {false, picked_square, placement_square, is_castling};
	}
	
	//redo input if the entry isn't 5 or 6 characters long
	if ((format.length() != MAX_FORMAT_LENGTH) &&
		(format.length() != (MAX_FORMAT_LENGTH + CASTLING_CHAR_LEN)))
	{
		std::cout << "invalid format. Cannot exceed valid character length. Try again\n";
		return { false, picked_square, placement_square, is_castling};
	}

	//redo if a separation mdash is missing
	if (format[MDASH_IDX] != '-') {
		std::cout << "invalid format. Mdash required to separate picked and placed squares. Try again\n";
		return { false, picked_square, placement_square, is_castling };
	}

	//find first two numbers from the obtained format
	picked_square = format.substr(0, 2);

	//check whether the first square selection has valid bounds. otherwise redo
	if (!validateBounds(format, picked_square, placement_square, picked)) {
		std::cout << "invalid format. Square out of bounds. Try again\n";
		return { false, picked_square, placement_square, is_castling };
	}

	placement_square = format.substr(3, 2);
		
	//redo if placement square is outside of valid bounds
	if (!validateBounds(format, picked_square, placement_square, placed) &&
		format.length() == MAX_FORMAT_LENGTH)
	{
		std::cout << "invalid format. Square out of bounds. Try again\n";
		return { false, picked_square, placement_square, is_castling };
	}

	//EXTRA CASTLING VALIDATION
	char* castling_option = &format[CASTLING_CHAR_IDX];

	std::string adjusted_placement_square = format.substr(4, 2); //adjust to offset for C

	//redo if castling positions were out of bounds
	if (*castling_option == 'C' &&
		format.length() == (MAX_FORMAT_LENGTH + CASTLING_CHAR_LEN) &&
		!validateBounds(format, picked_square, adjusted_placement_square, placed))
	{
		std::cout << "invalid format. Castling squares out of bounds. Try again\n";
		return { false, picked_square, adjusted_placement_square, is_castling };
	}

	//return adjusted placement square if castling was valid
	if (*castling_option == 'C' &&
		format.length() == (MAX_FORMAT_LENGTH + CASTLING_CHAR_LEN) &&
		validateBounds(format, picked_square, adjusted_placement_square, placed))
	{
		return { true, picked_square, adjusted_placement_square, is_castling=true};
	}

	//return valid data for a regular move occurance
	return { true, picked_square, placement_square};
}

bool PlayerInput::validateBounds(std::string& format, std::string& picked_square, std::string& placement_square, PlayerInputFlags::ValidationSquare square_type)
{
	using enum PlayerInputFlags::ValidationSquare;

	if (picked_square == placement_square) {
		return false;
	}

	if
	(
		square_type == picked &&
		(
			(picked_square[LETTER] < 'a' || picked_square[LETTER] > 'h') ||
			(picked_square[NUMBER] < '1' || picked_square[NUMBER] > '8')
		)
	)
	{
		return false;
	}

	if
	(
		square_type == placed &&
		(
			(placement_square[LETTER] < 'a' || placement_square[LETTER] > 'h') ||
			(placement_square[NUMBER] < '1' || placement_square[NUMBER] > '8')
		)
	)
	{
		return false;
	}

	return true;
}


int PlayerInput::convertToSquareIndex(std::string& square) { // im getting some weird numbers going on in here

	int file = square[0] - 'a';
	int rank = square[1] - '1';

	return file + (8 * rank);
}

void PlayerInput::invalidPick()
{
	std::cout << "you picked the wrong piece. Try again\n";
	return;
}

bool PlayerInput::turnValidation(InitGameState::Board& board, MovementData& MOVEMENT_DATA, bool WHITE_COLOR, bool BLACK_COLOR)
{
	using enum occupancyInfo::occupancy;

	const bool PICKED_SQUARE_EMPTY = (board.occupancy[white] & (1ULL << MOVEMENT_DATA.picked_square_idx)) |
									 (board.occupancy[black] & (1ULL << MOVEMENT_DATA.picked_square_idx))
	;

	const bool BOTH_WHITE = (MOVEMENT_DATA.attacker_color == 0 && WHITE_COLOR == 1);
	const bool BOTH_BLACK = (MOVEMENT_DATA.attacker_color == 1 && BLACK_COLOR == 1);

	const bool IS_CORRECT = PICKED_SQUARE_EMPTY && (BOTH_WHITE || BOTH_BLACK);

	return IS_CORRECT;
}