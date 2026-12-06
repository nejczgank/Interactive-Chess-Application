#include <iostream>
#include <cstdint>
#include "init_game_state.h"
#include "player_input.h"
#include "display.h"
#include "movement_data_component.h"
#include "movement_data_system.h"
#include "move_validation_system.h"
#include "board_updating_system.h"
#include "positional_eval_component.h"
#include "positional_eval_system.h"
#include "eval_check_and_mate_system.h"
#include "stalemate_data_component.h"
#include "trace_path_component.h"
#include "king_subopt_info.h"
#include "extract_ray_type_info.h"
#include "en_passant_state_component.h"
#include "game_state_component.h"
#include "extract_path_component.h"
#include "check_type_eval_flags_info.h"
#include "eval_board_state_edit_info.h"
#include "check_result_flags_info.h"
#include "player_input_flags.h"
#include "castling_data_component.h"
#include "castling_validation_system.h"

namespace App
{
	enum Labels
	{
		NO_VALID_TURN = 0,
		NO_VALID_PLACEMENT = 0ULL
	};
}

int main() {

	//scoped enum declaration
	using enum App::Labels;
	using enum moveInfo::move;
	using enum ExtractRayTypeInfo::ray_type;
	using enum CheckResultFlagsInfo::eval_flags;
	using enum CastlingData::Labels;

	//Initialize game state
	InitGameState init_board{};
	InitGameState::Board board = init_board.getInitBoardState();

	//Initialize movement state,
	MovementData movement_data{};

	//En passant state component
	EnPassantStateComponent en_passant_data{}; //used for move reversa l

	//Create state for an AI instance
	PositionalEvalComponent pos_eval_data{};

	//Initialize stalemate data
	StalemateDataComponent stalemate_data{};

	//Initialize all possible valid moves a piece can take
	uint64_t valid_moves{};

	//Initialize validated placement bit information
	uint64_t valid_piece_placement{};

	//Initialize castling tracking data
	CastlingStateComponent track_castling_state
	{
		not_moved, not_moved, not_moved, not_moved, //rooks
		not_moved, not_moved,						//kings
		not_castled, not_castled
	};

	//Initialize castling movement data
	CastlingMoveData castling_move_data{};

	//Initialize castling context
	CastlingDataContext castling_ctx
	{
		track_castling_state,
		castling_move_data
	};

	//Introduce Context Parameter Object
	GameStateContextComponent game_state_ctx{
		board,
		movement_data,
		pos_eval_data,
		en_passant_data,
		castling_ctx
	};

	//Initialize player turn state
	bool white_turn = 0;
	bool black_turn = 1;

	//Initialize checkmate data
	std::string winner{};
	int eval_check{};
	int prev_check{};

	while (true) {
		//---------------//---------------//--------------- PREPERATION ---------------//---------------//---------------//---------------
		//Draw board
		Display::displayBoard(&board);

		//Input validation
		auto [picked_square_idx, placement_square_idx, is_castling] = PlayerInput::moveHandling(); //obtain square indices
		
		//Determine color of the picked and placed piece
		GetMovementInfoSystem::basicInfo(board, movement_data, picked_square_idx, placement_square_idx);

		//enforce picked piece color correctness, and disallow an empty square to represent the picked piece
		const int TURN = PlayerInput::turnValidation(board, movement_data, white_turn, black_turn);

		if (TURN == NO_VALID_TURN)
		{
			PlayerInput::invalidPick();
			continue;
		} 
		//---------------//---------------//--------------- MOVEMENT VALIDATION ---------------//---------------//---------------//---------------
		//Obtain movement data for the picked piece
		GetMovementInfoSystem::pickingInfo(board, movement_data);

		//Validate legal moves for the picked piece
		ExtractPathComponent probe_path_data{ {}, attack_ray };

		if (!is_castling)
		{
			//Obtain a mask of possible legal moves
			valid_moves = MoveValidationSystem::validator(board, movement_data, probe_path_data);

			//Look if there are any legal moves, to enforce correctness
			valid_piece_placement = BoardUpdatingSystem::movementValidation(movement_data, valid_moves);
		}
		else if (is_castling)
		{
			//obtain a mask of where you should castle to
			castling_move_data = CastlingValidation::castlingValidator(game_state_ctx);
		}

		//early exit whether there are no valid ordinary moves
		if (valid_piece_placement == NO_VALID_PLACEMENT &&
			!is_castling)
		{
			PlayerInput::outOfScope();
			continue;
		}
		//early exit whether the specified castling move cannot be executed
		else if (
			castling_move_data.king_placement == NO_VALID_PLACEMENT &&
			is_castling)
		{
			PlayerInput::outOfScope();
			continue;
		}

		//Obtain movement data for the placed piece
		GetMovementInfoSystem::placementInfo(board, movement_data);

		//---------------//---------------//--------------- CHECK VALIDATION / GAME ENDING CONDITION ---------------//---------------//---------------//---------------
		
		//obtain an evaluation regarding checks or checkmates
		if (!is_castling)
		{
			eval_check = EvalCheckAndMateSystem::checkmateHandler(game_state_ctx, valid_piece_placement);
		}
		else if (is_castling)
		{
			eval_check = EvalCheckAndMateSystem::checkmateHandler(game_state_ctx);
		}
		
		//determine check and update state of the game
		switch (eval_check)
		{
		case discovered:
			std::cout << "Illegal move. King exposed to an incoming attack\n";
			continue;
		case check:
			if (prev_check == check)
			{
				std::cout << "Illegal move. Check not resolved\n";
				continue;
			}
			std::cout << "Check\n";
			break;
		case checkmate:
			if (!is_castling)
			{
				BoardUpdatingSystem::updateBoards(game_state_ctx, valid_piece_placement);
			}
			else if(is_castling)
			{
				BoardUpdatingSystem::enactCastlingMove(game_state_ctx);
			}
			Display::displayBoard(&board);
			winner = movement_data.attacker_color == 0 ? "White" : "Black";
			std::cout << "Checkmate " << winner << " wins!\n\n\n";
			return 0;
		};
		//std::cout << eval_check << '\n';

		//---------------//---------------//--------------- UPDATE STATE ---------------//---------------//---------------//---------------

		//Update the board with new values
		if (!is_castling)
		{
			BoardUpdatingSystem::updateBoards(game_state_ctx, valid_piece_placement);
		}
		else if(is_castling)
		{
			BoardUpdatingSystem::enactCastlingMove(game_state_ctx);
		}
		
		//Check whether any of the pieces required for castling have moved off their initial spots, thus preventing castling
		BoardUpdatingSystem::castlingPiecesMovement(game_state_ctx);

		//Update turn state
		white_turn ^= 1;
		black_turn ^= 1;

		//previous check state
		prev_check = eval_check;
		//---------------//---------------//---------------//---------------//---------------//---------------//---------------//---------------
	}

	std::cin.ignore();
	return 0;
}

//tomorrow:
//serious issues with castling to the right:
// the appropriate e1-Cg1 fails at input validation FIXED
// doing e1-Cf1 works when it shouldn't by taking your leftmost rook and castling with that one FIXED
// the following moves also fuck up checkmate validation for some reason:
// a2-a3, e8-Cc8, e8-Cg8, e1-Cc1, a7-a6, e1-Cc1 <- check somehow resolves to 1 aka discovered FIXED
// if castling a2-a3 and then attempting to do the same with e8-Cg8 it says invalid while the a3 pawn turns to an enemy king...

//castling move reversal:
// you have to adjust movement data when you castle. picked pieces I think cuz it matters for check validation I think
// and also you gotta ensure that move reversal will work with this sloppy architecture
//complete stalemates

//today:
//okay so the issue comes to how checkmate is handled when castling. I have decided to bifrucate the program. therefore these are my tasks today:
//1. move reversal for castling	DONE
//2. glueing together a separate checkmate validation when castling is concerned
//maybe I'll have enough time left to tackle the real issue which is incorporating stalemates and the issues they produce to the program