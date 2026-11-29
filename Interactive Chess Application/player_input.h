#pragma once
#include <iostream>
#include <string>
#include <tuple>
#include <unordered_map>
#include "movement_data_component.h"
#include "init_game_state.h"
#include "occupancy_info.h"
#include "player_input_flags.h"

class PlayerInput {
public:

	struct ValidationComponent
	{
		bool is_valid{};
		std::string picked_square{};
		std::string placement_square{};
	};

	static std::tuple<int, int> moveHandling();
	static void outOfScope();
	static bool turnValidation(InitGameState::Board&, MovementData&, bool, bool);
	static void invalidPick();
private:
	static std::tuple<std::string, std::string> getInput();
	static ValidationComponent validateInput(std::string&);
	static bool validateBounds(std::string&, std::string&, std::string&, PlayerInputFlags::ValidationSquare);
	static int convertToSquareIndex(std::string& square);
	//additional function to convet to algebraic notation
};