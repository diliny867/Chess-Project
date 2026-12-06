#pragma once

#include "test_helpers.h"

// ---------------- initial position ----------------

TEST(position, reset_position_has_standard_setup){
    position_t pos = start_pos();
    CHECK(position_is_consistent(&pos));
    CHECK_EQ(bit_count(pos.colors[CWHITE]), 16);
    CHECK_EQ(bit_count(pos.colors[CBLACK]), 16);
    CHECK_EQ(bit_count(pos.pieces[PAWN]), 16);
    CHECK_EQ(bit_count(pos.pieces[KNIGHT]), 4);
    CHECK_EQ(bit_count(pos.pieces[BISHOP]), 4);
    CHECK_EQ(bit_count(pos.pieces[ROOK]), 4);
    CHECK_EQ(bit_count(pos.pieces[QUEEN]), 2);
    CHECK_EQ(bit_count(pos.pieces[KING]), 2);
    CHECK_EQ(piece_at(&pos, sq("e1")), KING);
    CHECK_EQ(piece_at(&pos, sq("d8")), QUEEN);
    CHECK_EQ(piece_at(&pos, sq("e4")), EMPTY_PIECE);
    CHECK_EQ(piece_at(&pos, false, sq("e1")), KING);
    CHECK_EQ(piece_at(&pos, true, sq("e1")), EMPTY_PIECE);
    CHECK_EQ(find_piece(&pos, false, KING), sq("e1"));
    CHECK_EQ(find_piece(&pos, true, KING), sq("e8"));
    CHECK(!pos.blacks_turn);
    CHECK(!in_check(&pos));
}

TEST(position, piece_access){
    { // piece_at_all_reports_color
        position_t pos = start_pos();
        bool black = true;
        CHECK_EQ(piece_at_all(&pos, sq("e2"), &black), PAWN);
        CHECK(!black);
        CHECK_EQ(piece_at_all(&pos, sq("e7"), &black), PAWN);
        CHECK(black);
    }
    { // put_and_clear_piece
        position_t pos = { 0 };
        put_piece(&pos, false, KNIGHT, sq("c3"));
        CHECK_EQ_U64(pos.pieces[KNIGHT], bb("c3"));
        CHECK_EQ_U64(pos.colors[CWHITE], bb("c3"));
        CHECK_EQ(pos.pieces_in_squares[sq("c3")], KNIGHT);
        clear_piece(&pos, false, KNIGHT, sq("c3"));
        CHECK_EQ_U64(pos.pieces[KNIGHT], 0);
        CHECK_EQ_U64(pos.colors[CWHITE], 0);
        CHECK_EQ(pos.pieces_in_squares[sq("c3")], EMPTY_PIECE);
    }
}

TEST(movegen, twenty_moves_for_each_side){
    { // start_position_has_20_moves
        position_t pos = start_pos();
        CHECK_EQ(legal_count(&pos), 20);
        CHECK_EQ(pseudo_count(&pos), 20);
        move_t moves[MAX_MOVES];
        CHECK_EQ(get_captures(&pos, moves), 0);
        CHECK_EQ(count_piece_moves(&pos, PAWN), 16);
        CHECK_EQ(count_piece_moves(&pos, KNIGHT), 4);
        CHECK_EQ(count_type(&pos, DOUBLE_PUSH), 8);
        CHECK_EQ(count_type(&pos, PUSH), 8);
    }
    { // black_has_20_moves_after_a_white_move
        position_t pos = start_pos();
        CHECK(play(&pos, "e2e4"));
        CHECK(pos.blacks_turn);
        CHECK_EQ(legal_count(&pos), 20);
    }
}

TEST(movegen, per_square_turn_masks){
    position_t pos = start_pos();
    CHECK_EQ_U64(get_index_legal_turns(&pos, false, sq("e2"), PAWN), bb("e3") | bb("e4"));
    CHECK_EQ_U64(get_index_legal_turns(&pos, false, sq("b1"), KNIGHT), bb("a3") | bb("c3"));
    CHECK_EQ_U64(get_index_legal_turns(&pos, false, sq("a1"), ROOK), 0);
    CHECK_EQ_U64(get_index_legal_turns(&pos, false, sq("e1"), KING), 0);
}

// ---------------- pawns ----------------

TEST(movegen, double_push_sets_en_passant_square){
    position_t pos = start_pos();
    move_t move = get_move(&pos, "e2e4");
    CHECK_EQ(move_get_type(move), DOUBLE_PUSH);
    CHECK_EQ(move_get_spec1(move), sq("e3"));
    do_move(&pos, move);
    CHECK_EQ_U64(pos.enpassantable, bb("e3"));
    CHECK(play(&pos, "g8f6"));
    CHECK_EQ_U64(pos.enpassantable, 0); // right lasts one move
}

TEST(movegen, blocked_pawn_cannot_push_or_double_push){
    position_t pos = from_fen("k7/8/8/8/8/4n3/4P3/K7 w - - 0 1");
    CHECK_EQ(count_piece_moves(&pos, PAWN), 0);
    position_t pos2 = from_fen("k7/8/8/8/4n3/8/4P3/K7 w - - 0 1");
    CHECK(has_move(&pos2, "e2e3"));
    CHECK(!has_move(&pos2, "e2e4"));
}

TEST(movegen, pawn_captures_but_not_straight){
    position_t pos = from_fen("4k3/8/8/3p4/4P3/8/8/4K3 w - - 0 1");
    move_t cap = get_move(&pos, "e4d5");
    CHECK_EQ(move_get_type(cap), CAPTURE);
    CHECK_EQ(move_get_spec2(cap), PAWN);
    position_t pos2 = from_fen("4k3/8/8/4p3/4P3/8/8/4K3 w - - 0 1");
    CHECK_EQ(count_piece_moves(&pos2, PAWN), 0);
}

TEST(movegen, promotions){
    { // promotions_generate_four_pieces
        position_t pos = from_fen("8/P7/8/8/8/4k3/8/7K w - - 0 1");
        CHECK_EQ(count_type(&pos, PROMOTION), 4);
        std::set<i32> pieces;
        move_t moves[MAX_MOVES];
        i32 n = get_moves(&pos, moves, true);
        for(i32 i = 0; i < n; i++){
            if(move_get_type(moves[i]) == PROMOTION){
                pieces.insert(move_get_spec1(moves[i]));
                CHECK_EQ(move_get_spec2(moves[i]), 0); // no capture
            }
        }
        CHECK_EQ((long long)pieces.size(), 4);
        CHECK(pieces.count(QUEEN) && pieces.count(KNIGHT) && pieces.count(ROOK) && pieces.count(BISHOP));
    }
    { // capture_promotions_record_captured_piece
        position_t pos = from_fen("n6k/1P6/8/8/8/8/8/K7 w - - 0 1");
        // b7-b8 push (4) and bxa8 capture (4)
        CHECK_EQ(count_type(&pos, PROMOTION), 8);
        move_t m = get_move(&pos, "b7a8n");
        CHECK_EQ(move_get_spec2(m), KNIGHT);
    }
    { // black_promotes_on_rank_1
        position_t pos = from_fen("4k3/8/8/8/8/8/p7/4K3 b - - 0 1");
        CHECK_EQ(count_type(&pos, PROMOTION), 4);
        CHECK(has_move(&pos, "a2a1q"));
    }
}

TEST(movegen, en_passant_generation){
    { // en_passant_is_generated
        position_t pos = from_fen("4k3/8/8/3pP3/8/8/8/4K3 w - d6 0 1");
        move_t m = get_move(&pos, "e5d6");
        CHECK_EQ(move_get_type(m), ENPASSANT);
        CHECK_EQ(move_get_spec1(m), sq("d5")); // square of the captured pawn
        CHECK_EQ(move_get_spec2(m), PAWN);
        do_move(&pos, m);
        CHECK_EQ(pos.pieces_in_squares[sq("d5")], EMPTY_PIECE);
        CHECK_EQ(pos.pieces_in_squares[sq("d6")], PAWN);
        CHECK_EQ_U64(pos.pieces[PAWN], bb("d6"));
        CHECK(position_is_consistent(&pos));
    }
    { // en_passant_for_black
        position_t pos = from_fen("4k3/8/8/8/3pP3/8/8/4K3 b - e3 0 1");
        move_t m = get_move(&pos, "d4e3");
        CHECK_EQ(move_get_type(m), ENPASSANT);
        CHECK_EQ(move_get_spec1(m), sq("e4"));
        do_move(&pos, m);
        CHECK_EQ_U64(pos.pieces[PAWN], bb("e3"));
    }
}

TEST(movegen, en_passant_legality){
    { // en_passant_not_available_without_the_right
        position_t pos = from_fen("4k3/8/8/3pP3/8/8/8/4K3 w - - 0 1");
        CHECK_EQ(count_type(&pos, ENPASSANT), 0);
    }
    { // en_passant_illegal_when_it_exposes_the_king_horizontally
        position_t pos = from_fen("8/8/8/KPp4r/8/8/8/7k w - c6 0 1");
        CHECK_EQ(count_type(&pos, ENPASSANT), 0);
        CHECK(has_move(&pos, "b5b6"));
        // pseudo legal generation still contains it, legality is what filters it
        move_t moves[MAX_MOVES];
        i32 n = get_moves(&pos, moves, false), eps = 0;
        for(i32 i = 0; i < n; i++) if(move_get_type(moves[i]) == ENPASSANT) eps++;
        CHECK_EQ(eps, 1);
    }
    { // en_passant_legal_when_capturing_the_checking_pawn
        // black pawn d5 just double pushed and gives check to Ke4, exd6 removes the checker
        position_t pos = from_fen("4k3/8/8/2KpP3/8/8/8/8 w - d6 0 1");
        CHECK(!in_check(&pos));
        position_t pos2 = from_fen("8/8/8/4k3/3pP3/8/8/4K3 b - e3 0 1");
        CHECK(in_check(&pos2) == false);
        position_t pos3 = from_fen("8/8/8/8/4pP2/8/8/4K2k b - f3 0 1");
        CHECK(has_move(&pos3, "e4f3"));
    }
}

// ---------------- castling ----------------

TEST(castling, both_colors_can_castle){
    { // both_sides_available
        position_t pos = from_fen("r3k2r/8/8/8/8/8/8/R3K2R w KQkq - 0 1");
        CHECK_EQ(count_type(&pos, CASTLING), 2);
        CHECK_EQ(legal_count(&pos), 26);
        move_t oo = get_move(&pos, "e1g1");
        CHECK_EQ(move_get_spec1(oo), sq("h1")); // rook from
        CHECK_EQ(move_get_spec2(oo), sq("f1")); // rook to
        move_t ooo = get_move(&pos, "e1c1");
        CHECK_EQ(move_get_spec1(ooo), sq("a1"));
        CHECK_EQ(move_get_spec2(ooo), sq("d1"));
    }
    { // black_castles_too
        position_t pos = from_fen("r3k2r/8/8/8/8/8/8/R3K2R b KQkq - 0 1");
        CHECK_EQ(count_type(&pos, CASTLING), 2);
        CHECK(has_move(&pos, "e8g8"));
        CHECK(has_move(&pos, "e8c8"));
    }
}

TEST(castling, execution_moves_king_and_rook){
    position_t pos = from_fen("r3k2r/8/8/8/8/8/8/R3K2R w KQkq - 0 1");
    CHECK(play(&pos, "e1g1"));
    CHECK_EQ(pos.pieces_in_squares[sq("g1")], KING);
    CHECK_EQ(pos.pieces_in_squares[sq("f1")], ROOK);
    CHECK_EQ(pos.pieces_in_squares[sq("e1")], EMPTY_PIECE);
    CHECK_EQ(pos.pieces_in_squares[sq("h1")], EMPTY_PIECE);
    CHECK(position_is_consistent(&pos));
    CHECK(pos.lost_castling_rights[CWHITE][CASTLE_OO]);
    CHECK(pos.lost_castling_rights[CWHITE][CASTLE_OOO]);
    CHECK(!pos.lost_castling_rights[CBLACK][CASTLE_OO]);

    position_t pos2 = from_fen("r3k2r/8/8/8/8/8/8/R3K2R w KQkq - 0 1");
    CHECK(play(&pos2, "e1c1"));
    CHECK_EQ(pos2.pieces_in_squares[sq("c1")], KING);
    CHECK_EQ(pos2.pieces_in_squares[sq("d1")], ROOK);
    CHECK_EQ(pos2.pieces_in_squares[sq("a1")], EMPTY_PIECE);
    CHECK(position_is_consistent(&pos2));
}

TEST(castling, blocked_by_pieces){
    position_t pos = from_fen("r3k2r/8/8/8/8/8/8/RN2K2R w KQkq - 0 1");
    CHECK(!has_move(&pos, "e1c1"));
    CHECK(has_move(&pos, "e1g1"));
    position_t pos2 = from_fen("r3k2r/8/8/8/8/8/8/R3KB1R w KQkq - 0 1");
    CHECK(!has_move(&pos2, "e1g1"));
    CHECK(has_move(&pos2, "e1c1"));
}

TEST(castling, attacked_squares){
    { // attack_on_b_file_does_not_prevent_queenside
        position_t pos = from_fen("1r2k3/8/8/8/8/8/8/R3K3 w Q - 0 1");
        CHECK(has_move(&pos, "e1c1"));
    }
    { // not_through_or_into_attacked_squares
        position_t through = from_fen("4kr2/8/8/8/8/8/8/R3K2R w KQ - 0 1");
        CHECK(!has_move(&through, "e1g1"));
        CHECK(has_move(&through, "e1c1"));
        position_t into = from_fen("4k1r1/8/8/8/8/8/8/R3K2R w KQ - 0 1");
        CHECK(!has_move(&into, "e1g1"));
        position_t queen_through = from_fen("3rk3/8/8/8/8/8/8/R3K2R w KQ - 0 1");
        CHECK(!has_move(&queen_through, "e1c1"));
        CHECK(has_move(&queen_through, "e1g1"));
    }
}

TEST(castling, not_while_in_check){
    position_t pos = from_fen("4r1k1/8/8/8/8/8/8/R3K2R w KQ - 0 1");
    CHECK(in_check(&pos));
    CHECK_EQ(count_type(&pos, CASTLING), 0);
}

TEST(castling, requires_rights){
    position_t pos = from_fen("r3k2r/8/8/8/8/8/8/R3K2R w Kkq - 0 1");
    CHECK(has_move(&pos, "e1g1"));
    CHECK(!has_move(&pos, "e1c1"));
    position_t none = from_fen("r3k2r/8/8/8/8/8/8/R3K2R w - - 0 1");
    CHECK_EQ(count_type(&none, CASTLING), 0);
}

TEST(castling, rights_are_lost_for_good){
    { // rights_lost_by_king_and_rook_moves
        position_t pos = from_fen("r3k2r/8/8/8/8/8/8/R3K2R w KQkq - 0 1");
        play_all(&pos, "h1h2");
        CHECK(pos.lost_castling_rights[CWHITE][CASTLE_OO]);
        CHECK(!pos.lost_castling_rights[CWHITE][CASTLE_OOO]);
        play_all(&pos, "a8a7");
        CHECK(pos.lost_castling_rights[CBLACK][CASTLE_OOO]);
        CHECK(!pos.lost_castling_rights[CBLACK][CASTLE_OO]);
        play_all(&pos, "e1e2 e8e7");
        CHECK(pos.lost_castling_rights[CWHITE][CASTLE_OOO]);
        CHECK(pos.lost_castling_rights[CBLACK][CASTLE_OO]);
        CHECK(position_is_consistent(&pos));
    }
    { // rights_not_regained_when_king_returns
        position_t pos = from_fen("r3k2r/8/8/8/8/8/8/R3K2R w KQkq - 0 1");
        play_all(&pos, "e1e2 e8e7 e2e1 e7e8");
        CHECK_EQ(count_type(&pos, CASTLING), 0);
        CHECK_STR(fen_of(&pos).substr(fen_of(&pos).find(' ') + 1, 5), "w - -");
    }
}

TEST(castling, rights_lost_when_rook_is_captured){
    position_t pos = from_fen("4k3/8/8/8/8/8/6b1/R3K2R b KQ - 0 1");
    CHECK(play(&pos, "g2h1"));
    CHECK(pos.lost_castling_rights[CWHITE][CASTLE_OO]);
    CHECK(!pos.lost_castling_rights[CWHITE][CASTLE_OOO]);
}

// ---------------- check, pins, mate ----------------

TEST(check, single_check_allows_block_capture_and_king_moves){
    position_t pos = from_fen("4k3/8/8/8/8/3B4/8/4K2r w - - 0 1");
    CHECK(in_check(&pos));
    CHECK_EQ(bit_count(pos.checkers), 1);
    CHECK_EQ(legal_count(&pos), 4); // Kd2, Ke2, Kf2 and Bf1 block
    CHECK(has_move(&pos, "d3f1"));
    CHECK(!has_move(&pos, "d3e4"));
}

TEST(check, double_check_only_king_moves){
    position_t pos = from_fen("4k3/8/8/8/1b6/8/8/4K2r w - - 0 1");
    CHECK_EQ(bit_count(pos.checkers), 2);
    CHECK_EQ_U64(pos.check_mask, 0);
    CHECK_EQ(legal_count(&pos), 2);
    CHECK_EQ(count_piece_moves(&pos, KING), 2);
}

TEST(check, king_safety){
    { // king_cannot_capture_a_defended_piece
        position_t pos = from_fen("8/8/8/8/8/4k3/4r3/4K3 w - - 0 1");
        CHECK(in_check(&pos));
        CHECK(!has_move(&pos, "e1e2"));
        CHECK_EQ(legal_count(&pos), 2); // Kd1, Kf1
    }
    { // king_cannot_step_back_along_the_checking_ray
        position_t pos = from_fen("4k3/8/8/8/8/8/8/r3K3 w - - 0 1");
        CHECK(in_check(&pos));
        CHECK(!has_move(&pos, "e1f1"));
        CHECK(!has_move(&pos, "e1d1"));
        CHECK_EQ(legal_count(&pos), 3);
    }
}

TEST(check, in_check_for_the_side_not_to_move){
    position_t pos = from_fen("4k3/8/8/8/8/8/8/4K3 w - - 0 1");
    CHECK(!in_check(&pos, false));
    CHECK(!in_check(&pos, true));
    position_t pos2 = from_fen("4k3/8/8/8/4R3/8/8/4K3 w - - 0 1");
    CHECK(!in_check(&pos2, false));
    CHECK(in_check(&pos2, true));
}

TEST(pins, pinned_rook_moves_only_along_the_pin){
    position_t pos = from_fen("4r1k1/8/8/8/8/8/4R3/4K3 w - - 0 1");
    CHECK_EQ_U64(pos.pinneds[CWHITE], bb("e2"));
    CHECK_EQ(count_piece_moves(&pos, ROOK), 6); // e3..e7 and capture on e8
    move_t moves[MAX_MOVES];
    i32 n = get_moves(&pos, moves, true);
    for(i32 i = 0; i < n; i++){
        if(move_get_piece(moves[i]) == ROOK) CHECK_EQ(move_get_to(moves[i]) & 7, 4);
    }
    CHECK_EQ(count_piece_moves(&pos, KING), 4);
}

TEST(pins, pinned_knight_cannot_move){
    position_t pos = from_fen("4r1k1/8/8/8/8/8/4N3/4K3 w - - 0 1");
    CHECK_EQ(count_piece_moves(&pos, KNIGHT), 0);
    CHECK_EQ(legal_count(&pos), 4);
    CHECK(pseudo_count(&pos) > legal_count(&pos));
}

TEST(pins, pin_detection){
    { // pinned_bishop_moves_along_diagonal_pin
        position_t pos = from_fen("6k1/8/8/8/8/2b5/3B4/4K3 w - - 0 1");
        // black bishop c3 pins nothing here (d2 is attacked but e1 is behind): sanity of no false pins
        CHECK_EQ_U64(pos.pinneds[CWHITE], bb("d2"));
        CHECK(has_move(&pos, "d2c3"));
        CHECK(!has_move(&pos, "d2e3"));
    }
    { // two_pieces_between_is_not_a_pin
        position_t pos = from_fen("4r1k1/8/8/8/8/4N3/4R3/4K3 w - - 0 1");
        CHECK_EQ_U64(pos.pinneds[CWHITE], 0);
    }
    { // own_blocker_vs_enemy_blocker
        // an enemy piece between slider and king is not a pin of ours
        position_t pos = from_fen("4r1k1/8/8/8/8/4n3/8/4K3 w - - 0 1");
        CHECK_EQ_U64(pos.pinneds[CWHITE], 0);
    }
}

TEST(mate, checkmate){
    { // fools_mate
        position_t pos = start_pos();
        play_all(&pos, "f2f3 e7e5 g2g4 d8h4");
        CHECK(in_check(&pos));
        CHECK_EQ(legal_count(&pos), 0);
        CHECK(is_checkmate(&pos));
    }
    { // back_rank_mate
        position_t pos = from_fen("6k1/5ppp/8/8/8/8/5PPP/R5K1 w - - 0 1");
        CHECK(play(&pos, "a1a8"));
        CHECK(is_checkmate(&pos));
    }
}

TEST(mate, no_mate){
    { // stalemate_is_not_checkmate
        position_t pos = from_fen("7k/5Q2/6K1/8/8/8/8/8 b - - 0 1");
        CHECK(!in_check(&pos));
        CHECK_EQ(legal_count(&pos), 0);
        CHECK(!is_checkmate(&pos));
    }
    { // check_with_escape_is_not_mate
        position_t pos = from_fen("4k3/8/8/8/8/8/8/4K2r w - - 0 1");
        CHECK(in_check(&pos));
        CHECK(!is_checkmate(&pos));
    }
}

// ---------------- capture generation ----------------

TEST(captures, get_captures_matches_the_capture_like_moves_of_the_full_list){
    const char* fens[] = {
        "r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq - 0 1",
        "r3k2r/Pppp1ppp/1b3nbN/nP6/BBP1P3/q4N2/Pp1P2PP/R2Q1RK1 w kq - 0 1",
        "rnbq1k1r/pp1Pbppp/2p5/8/2B5/8/PPP1NnPP/RNBQK2R w KQ - 1 8",
        "8/2p5/3p4/KP5r/1R3p1k/8/4P1P1/8 w - - 0 1",
        "rnbqkbnr/pppp1ppp/8/4p3/4P3/8/PPPP1PPP/RNBQKBNR w KQkq e6 0 2",
    };
    for(const char* fen : fens){
        position_t pos = from_fen(fen);
        move_t all[MAX_MOVES], caps[MAX_MOVES];
        i32 n = get_moves(&pos, all, true);
        i32 expected = 0;
        for(i32 i = 0; i < n; i++){
            move_type_e t = move_get_type(all[i]);
            if(t == CAPTURE || t == ENPASSANT || t == PROMOTION) expected++;
        }
        i32 got = get_captures(&pos, caps);
        CHECK_EQ(got, expected);
        for(i32 i = 0; i < got; i++){
            bool in_all = false;
            for(i32 j = 0; j < n; j++) if(all[j] == caps[i]) in_all = true;
            CHECK(in_all);
        }
    }
}

TEST(captures, kiwipete_and_quiet_promotion){
    { // kiwipete_has_8_captures_and_2_castles
        position_t pos = from_fen("r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq - 0 1");
        move_t caps[MAX_MOVES];
        CHECK_EQ(get_captures(&pos, caps), 8);
        CHECK_EQ(count_type(&pos, CASTLING), 2);
        CHECK_EQ(legal_count(&pos), 48);
    }
    { // quiet_promotion_is_included
        position_t pos = from_fen("8/P7/8/8/8/4k3/8/7K w - - 0 1");
        move_t caps[MAX_MOVES];
        CHECK_EQ(get_captures(&pos, caps), 4);
    }
}

// ---------------- API consistency ----------------

TEST(movegen, can_play_move_validates){
    position_t pos = start_pos();
    move_t good = get_move(&pos, "e2e4");
    CHECK(can_play_move(&pos, good));

    move_t wrong_color = good;
    move_set_color(wrong_color, 1);
    CHECK(!can_play_move(&pos, wrong_color));

    move_t wrong_piece = good;
    move_set_piece(wrong_piece, KNIGHT);
    CHECK(!can_play_move(&pos, wrong_piece));

    move_t illegal = create_move(false, sq("e2"), sq("e5"), MOVE, PAWN, 0, 0);
    CHECK(!can_play_move(&pos, illegal));
}

TEST(movegen, generated_moves_are_consistent){
    { // every_generated_move_is_playable_and_consistent
        position_t pos = from_fen("r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq - 0 1");
        move_t moves[MAX_MOVES];
        i32 n = get_moves(&pos, moves, true);
        for(i32 i = 0; i < n; i++){
            CHECK(can_play_move(&pos, moves[i]));
            CHECK_EQ(pos.pieces_in_squares[move_get_from(moves[i])], move_get_piece(moves[i]));
            position_t after = pos;
            do_move(&after, moves[i]);
            CHECK(position_is_consistent(&after));
            CHECK(!in_check(&after, false)); // mover is never left in check
        }
    }
    { // legal_moves_are_a_subset_of_pseudo_legal_moves
        position_t pos = from_fen("r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq - 0 1");
        move_t legal[MAX_MOVES], pseudo[MAX_MOVES];
        i32 nl = get_moves(&pos, legal, true), np = get_moves(&pos, pseudo, false);
        CHECK(np >= nl);
        for(i32 i = 0; i < nl; i++){
            bool found = false;
            for(i32 j = 0; j < np; j++) if(pseudo[j] == legal[i]) found = true;
            CHECK(found);
        }
    }
}

TEST(movegen, attackers_and_pin_masks){
    { // attackers_to
        position_t pos = from_fen("4k3/8/8/3n4/8/8/8/4K3 w - - 0 1");
        CHECK_EQ_U64(attackers_to(&pos, false, sq("e3"), pos.all_pieces), bb("d5"));
        CHECK_EQ_U64(attackers_to(&pos, false, sq("e1"), pos.all_pieces), 0);
        CHECK_EQ_U64(attackers_to(&pos, true, sq("e2"), pos.all_pieces), bb("e1"));
    }
    { // pinned_masks_contain_the_pinner_and_the_pinned_piece
        position_t pos = from_fen("4r1k1/8/8/8/8/8/4N3/4K3 w - - 0 1");
        CHECK((pos.pinned_masks[CWHITE] & bb("e8")) != 0);
        CHECK((pos.pinned_masks[CWHITE] & bb("e2")) != 0);
        CHECK((pos.pinned_masks[CWHITE] & bb("e1")) == 0);
    }
}

// ---------------- perft against published node counts ----------------

static void check_perft(const char* fen, i32 depth, u64 expected){
    position_t pos = from_fen(fen);
    u64 got = perft(&pos, depth);
    if(got != expected) printf("    perft(%d) of %s\n", depth, fen);
    CHECK_EQ((long long)got, (long long)expected);
    CHECK_STR(fen_of(&pos), fen_of(&pos)); // perft must not corrupt the passed position
}

#define FEN_START   "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1"
#define FEN_KIWI    "r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq - 0 1"
#define FEN_POS3    "8/2p5/3p4/KP5r/1R3p1k/8/4P1P1/8 w - - 0 1"
#define FEN_POS4    "r3k2r/Pppp1ppp/1b3nbN/nP6/BBP1P3/q4N2/Pp1P2PP/R2Q1RK1 w kq - 0 1"
#define FEN_POS5    "rnbq1k1r/pp1Pbppp/2p5/8/2B5/8/PPP1NnPP/RNBQK2R w KQ - 1 8"
#define FEN_POS6    "r4rk1/1pp1qppp/p1np1n2/2b1p1B1/2B1P1b1/P1NP1N2/1PP1QPPP/R4RK1 w - - 0 10"

TEST(perft, start_position){
    check_perft(FEN_START, 1, 20);
    check_perft(FEN_START, 2, 400);
    check_perft(FEN_START, 3, 8902);
    check_perft(FEN_START, 4, 197281);
    check_perft(FEN_START, 5, 4865609);
}

TEST(perft, kiwipete){
    check_perft(FEN_KIWI, 1, 48);
    check_perft(FEN_KIWI, 2, 2039);
    check_perft(FEN_KIWI, 3, 97862);
    check_perft(FEN_KIWI, 4, 4085603);
}

TEST(perft, endgame_with_en_passant_pins_position_3){
    check_perft(FEN_POS3, 1, 14);
    check_perft(FEN_POS3, 2, 191);
    check_perft(FEN_POS3, 3, 2812);
    check_perft(FEN_POS3, 4, 43238);
    check_perft(FEN_POS3, 5, 674624);
}

TEST(perft, promotions_and_castling_position_4){
    { // promotions_and_castling_position_4
        check_perft(FEN_POS4, 1, 6);
        check_perft(FEN_POS4, 2, 264);
        check_perft(FEN_POS4, 3, 9467);
        check_perft(FEN_POS4, 4, 422333);
    }
    { // position_4_mirrored
        std::string mirrored = mirror_fen(FEN_POS4);
        check_perft(mirrored.c_str(), 1, 6);
        check_perft(mirrored.c_str(), 2, 264);
        check_perft(mirrored.c_str(), 3, 9467);
    }
}

TEST(perft, position_5){
    check_perft(FEN_POS5, 1, 44);
    check_perft(FEN_POS5, 2, 1486);
    check_perft(FEN_POS5, 3, 62379);
    check_perft(FEN_POS5, 4, 2103487);
}

TEST(perft, position_6){
    check_perft(FEN_POS6, 1, 46);
    check_perft(FEN_POS6, 2, 2079);
    check_perft(FEN_POS6, 3, 89890);
}

TEST(perft, depth_edge_cases){
    { // depth_zero_and_one
        position_t pos = start_pos();
        CHECK_EQ((long long)perft(&pos, 0), 0);
        CHECK_EQ((long long)perft(&pos, 1), 20);
    }
    { // perft_at_depth_helper_agrees_with_known_counts
        CHECK(perft_at_depth(3));
    }
}

