#pragma once

#include "test_helpers.h"

// ---------------- small parsing helpers ----------------

TEST(text, numbers){
    { // write_and_read_unsigned_roundtrip
        char buf[16] = { 0 };
        u32 values[] = { 0, 7, 10, 99, 100, 12345, 4000000000u };
        for(u32 v : values){
            memset(buf, 0, sizeof(buf));
            i32 written = write_unsigned(buf, v);
            CHECK_EQ(written, (i32)strlen(buf));
            u32 back = 123;
            read_unsigned(buf, &back);
            CHECK_EQ(back, v);
        }
    }
    { // read_unsigned_consumes_digits_and_one_delimiter
        u32 value = 0;
        char text[] = "42 rest";
        i32 consumed = read_unsigned(text, &value);
        CHECK_EQ(value, 42);
        CHECK_EQ(consumed, 3);
    }
}

TEST(text, measuring_and_characters){
    { // measure_whitespace_and_words
        CHECK_EQ(measure_whitespace((char*)"   abc"), 3);
        CHECK_EQ(measure_whitespace((char*)"abc"), 0);
        CHECK_EQ(measure_nonwhitespace((char*)"abc def"), 3);
        i32 length = 0;
        i32 advanced = measure_next_text((char*)"  e4 e5", &length);
        CHECK_EQ(length, 2);
        CHECK_EQ(advanced, 4);
    }
    { // file_and_rank_chars
        CHECK(is_file_char('a') && is_file_char('h'));
        CHECK(!is_file_char('i') && !is_file_char('A'));
        CHECK(is_rank_char('1') && is_rank_char('8'));
        CHECK(!is_rank_char('0') && !is_rank_char('9'));
    }
}

TEST(text, lookup_helpers){
    { // fen_piece_codes
        bool black = true;
        CHECK_EQ(parse_piece_fen_code('P', &black), PAWN);
        CHECK(!black);
        CHECK_EQ(parse_piece_fen_code('q', &black), QUEEN);
        CHECK(black);
        CHECK_EQ(parse_piece_fen_code('K', &black), KING);
        CHECK_EQ(parse_piece_fen_code('x', &black), EMPTY_PIECE);
        CHECK_EQ(parse_piece_fen_code('N', NULL), KNIGHT);
    }
    { // square_code_table
        CHECK_STR(square_codes[0], "a1");
        CHECK_STR(square_codes[7], "h1");
        CHECK_STR(square_codes[63], "h8");
        CHECK_STR(square_codes[sq("e4")], "e4");
    }
    { // index_reverse_file_is_an_involution
        CHECK_EQ(index_reverse_file(0), 7);
        CHECK_EQ(index_reverse_file(7), 0);
        CHECK_EQ(index_reverse_file(sq("e4")), sq("d4"));
        for(i32 i = 0; i < 64; i++) CHECK_EQ(index_reverse_file(index_reverse_file(i)), i);
    }
}

// ---------------- FEN ----------------

TEST(fen, roundtrip){
    const char* fens[] = {
        "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1",
        "r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq - 0 1",
        "8/2p5/3p4/KP5r/1R3p1k/8/4P1P1/8 w - - 0 1",
        "rnbqkbnr/pppp1ppp/8/4p3/4P3/8/PPPP1PPP/RNBQKBNR w KQkq e6 0 2",
        "rnbqkbnr/pppppppp/8/8/4P3/8/PPPP1PPP/RNBQKBNR b KQkq e3 0 1",
        "r3k2r/8/8/8/8/8/8/R3K2R w Kq - 0 40",
        "4k3/8/8/8/8/8/8/4K3 b - - 0 150",
    };
    for(const char* fen : fens){
        position_t pos = from_fen(fen);
        CHECK_STR(fen_of(&pos), fen);
        CHECK(position_is_consistent(&pos));
    }
}

TEST(fen, parses_fields){
    { // parses_side_castling_clocks_and_en_passant
        position_t pos = from_fen("r3k2r/8/8/8/8/8/8/R3K2R b Kq - 37 50");
        CHECK(pos.blacks_turn);
        CHECK(!pos.lost_castling_rights[CWHITE][CASTLE_OO]);
        CHECK(pos.lost_castling_rights[CWHITE][CASTLE_OOO]);
        CHECK(pos.lost_castling_rights[CBLACK][CASTLE_OO]);
        CHECK(!pos.lost_castling_rights[CBLACK][CASTLE_OOO]);
        CHECK_EQ(pos.turns_passed, 49 * 2 + 1);

        position_t ep = from_fen("rnbqkbnr/pppp1ppp/8/4p3/4P3/8/PPPP1PPP/RNBQKBNR w KQkq e6 0 2");
        CHECK_EQ_U64(ep.enpassantable, bb("e6"));
        CHECK_EQ(ep.turns_passed, 2);
    }
    { // halfmove_clock_is_kept
        position_t pos = from_fen("4k3/8/8/8/8/8/8/4K3 b - - 99 150");
        CHECK_EQ(pos.halfmove_clock, 99);
        CHECK_STR(fen_of(&pos), "4k3/8/8/8/8/8/8/4K3 b - - 99 150");
    }
}

TEST(fen, orientation_and_whitespace){
    { // piece_placement_orientation
        position_t pos = from_fen("r7/8/8/8/8/8/8/K6k w - - 0 1");
        CHECK_EQ(piece_at(&pos, sq("a8")), ROOK);
        CHECK_EQ(piece_at(&pos, sq("a1")), KING);
        CHECK_EQ(piece_at(&pos, sq("h1")), KING);
        CHECK(pos.colors[CBLACK] & bb("a8"));
        CHECK(pos.colors[CBLACK] & bb("h1"));
        CHECK(pos.colors[CWHITE] & bb("a1"));
    }
    { // leading_whitespace_is_skipped
        position_t pos = from_fen("   4k3/8/8/8/8/8/8/4K3 w - - 0 1");
        CHECK_EQ(bit_count(pos.all_pieces), 2);
        CHECK_EQ(piece_at(&pos, sq("e1")), KING);
    }
}

TEST(fen, invalid_and_truncated_input){
    { // invalid_input_falls_back_to_start_position
        position_t start = start_pos();
        position_t garbage = from_fen("garbage");
        CHECK_STR(fen_of(&garbage), fen_of(&start));
        position_t empty = from_fen("");
        CHECK_STR(fen_of(&empty), fen_of(&start));
        position_t too_many = from_fen("rnbqkbnrr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1");
        CHECK_STR(fen_of(&too_many), fen_of(&start));
        position_t too_few = from_fen("rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP w KQkq - 0 1");
        CHECK_STR(fen_of(&too_few), fen_of(&start));
    }
    { // truncated_fen_keeps_what_was_parsed
        position_t pos = from_fen("4k3/8/8/8/8/8/8/4K3 b");
        CHECK(pos.blacks_turn);
        CHECK_EQ(bit_count(pos.all_pieces), 2);
        position_t board_only = from_fen("4k3/8/8/8/8/8/8/4K3");
        CHECK(!board_only.blacks_turn);
        CHECK_EQ(bit_count(board_only.all_pieces), 2);
    }
}

TEST(fen, output_uses_a_ring_of_static_buffers){
    position_t pos = start_pos();
    char* p1 = position_to_fen(&pos);
    char* p2 = position_to_fen(&pos);
    char* p3 = position_to_fen(&pos);
    char* p4 = position_to_fen(&pos);
    char* p5 = position_to_fen(&pos);
    CHECK(p1 != p2 && p2 != p3 && p3 != p4);
    CHECK(p1 == p5);
}

TEST(fen, output_after_moves){
    { // castling_field_after_moves
        position_t pos = start_pos();
        play_all(&pos, "e2e4 e7e5 g1f3 g8f6 e1e2");
        CHECK_STR(fen_of(&pos), "rnbqkb1r/pppp1ppp/5n2/4p3/4P3/5N2/PPPPKPPP/RNBQ1B1R b kq - 3 3");
    }
    { // fullmove_counter_after_black_moves
        position_t pos = start_pos();
        play_all(&pos, "e2e4");
        CHECK_STR(fen_of(&pos), "rnbqkbnr/pppppppp/8/8/4P3/8/PPPP1PPP/RNBQKBNR b KQkq e3 0 1");
        play_all(&pos, "c7c5");
        CHECK_STR(fen_of(&pos), "rnbqkbnr/pp1ppppp/8/2p5/4P3/8/PPPP1PPP/RNBQKBNR w KQkq c6 0 2");
    }
}

// ---------------- PGN writing ----------------

TEST(pgn_write, basic_moves){
    { // simple_moves
        position_t pos = start_pos();
        CHECK_STR(pgn_of(&pos, "e2e4"), "e4");
        CHECK_STR(pgn_of(&pos, "g1f3"), "Nf3");
        CHECK_STR(pgn_of(&pos, "b1c3"), "Nc3");
    }
    { // captures
        position_t pos = from_fen("4k3/8/8/3p4/4P3/8/8/4K3 w - - 0 1");
        CHECK_STR(pgn_of(&pos, "e4d5"), "exd5");
        position_t pos2 = from_fen("4k3/8/4p3/8/3N4/8/8/4K3 w - - 0 1");
        CHECK_STR(pgn_of(&pos2, "d4e6"), "Nxe6");
    }
    { // en_passant
        position_t pos = from_fen("4k3/8/8/3pP3/8/8/8/4K3 w - d6 0 1");
        CHECK_STR(pgn_of(&pos, "e5d6"), "exd6");
    }
}

TEST(pgn_write, castling){
    position_t pos = from_fen("r3k2r/8/8/8/8/8/8/R3K2R w KQkq - 0 1");
    CHECK_STR(pgn_of(&pos, "e1g1"), "O-O");
    CHECK_STR(pgn_of(&pos, "e1c1"), "O-O-O");
    position_t black = from_fen("r3k2r/8/8/8/8/8/8/R3K2R b KQkq - 0 1");
    CHECK_STR(pgn_of(&black, "e8g8"), "O-O");
    CHECK_STR(pgn_of(&black, "e8c8"), "O-O-O");
}

TEST(pgn_write, promotions){
    { // promotions
        position_t pos = from_fen("8/P7/8/8/8/4k3/8/7K w - - 0 1");
        CHECK_STR(pgn_of(&pos, "a7a8q"), "a8=Q");
        CHECK_STR(pgn_of(&pos, "a7a8n"), "a8=N");
        position_t cap = from_fen("n6k/1P6/8/8/8/8/8/K7 w - - 0 1");
        CHECK_STR(pgn_of(&cap, "b7a8n"), "bxa8=N");
    }
    { // quiet_promotion_has_no_capture_marker
        // spec2 of a quiet promotion must be 0, a stray non zero value would print as a capture
        position_t pos = from_fen("8/P7/8/8/8/4k3/8/7K w - - 0 1");
        move_t move = get_move(&pos, "a7a8q");
        CHECK_EQ(move_get_spec2(move), 0);
        CHECK(pgn_of(&pos, move).find('x') == std::string::npos);
    }
}

TEST(pgn_write, check_and_mate_markers){
    position_t check = from_fen("rnbqkbnr/ppppp1pp/8/5p2/4P3/8/PPPP1PPP/RNBQKBNR w KQkq f6 0 2");
    CHECK_STR(pgn_of(&check, "d1h5"), "Qh5+");
    position_t mate = from_fen("r1bqkb1r/pppp1ppp/2n2n2/4p2Q/2B1P3/8/PPPP1PPP/RNB1K1NR w KQkq - 4 4");
    CHECK_STR(pgn_of(&mate, "h5f7"), "Qxf7#");
}

TEST(pgn_write, disambiguation_by_file_or_rank){
    { // disambiguation_by_file
        position_t pos = from_fen("4k3/8/8/8/8/8/7K/R5R1 w - - 0 1");
        CHECK_STR(pgn_of(&pos, "a1d1"), "Rad1");
        CHECK_STR(pgn_of(&pos, "g1d1"), "Rgd1");
    }
    { // disambiguation_by_rank
        position_t pos = from_fen("4k3/8/8/R7/8/8/7K/R7 w - - 0 1");
        CHECK_STR(pgn_of(&pos, "a1a3"), "R1a3");
        CHECK_STR(pgn_of(&pos, "a5a3"), "R5a3");
    }
}

TEST(pgn_write, disambiguation_by_both_and_pins){
    { // disambiguation_by_file_and_rank
        position_t pos = from_fen("7k/8/8/8/8/Q7/8/Q1Q1K3 w - - 0 1");
        CHECK_STR(pgn_of(&pos, "a1c3"), "Qa1c3+"); // also checks the king on h8
    }
    { // no_disambiguation_when_the_other_piece_is_pinned
        // second knight is pinned and cannot actually move to f3
        position_t pos = from_fen("4r1k1/8/8/8/8/8/4N3/4K1N1 w - - 0 1");
        CHECK_STR(pgn_of(&pos, "g1f3"), "Nf3");
    }
}

TEST(pgn_write, movetext){
    { // movetext_from_a_move_list
        position_t pos = start_pos();
        position_t tmp = pos;
        move_t moves[3];
        moves[0] = get_move(&tmp, "e2e4"); do_move(&tmp, moves[0]);
        moves[1] = get_move(&tmp, "e7e5"); do_move(&tmp, moves[1]);
        moves[2] = get_move(&tmp, "g1f3"); do_move(&tmp, moves[2]);
        CHECK_STR(moves_to_pgn(&pos, moves, 3), "1. e4 e5 2. Nf3 ");
    }
    { // line_text_for_white_and_black_to_move
        char buf[128] = { 0 };
        position_t pos = start_pos();
        position_t tmp = pos;
        move_t line[3];
        line[0] = get_move(&tmp, "e2e4"); do_move(&tmp, line[0]);
        line[1] = get_move(&tmp, "e7e5"); do_move(&tmp, line[1]);
        line[2] = get_move(&tmp, "g1f3");
        write_move_line(buf, &pos, line, 3);
        CHECK_STR(buf, "1. e4 e5 2. Nf3 ");

        position_t after_e4 = start_pos();
        play_all(&after_e4, "e2e4");
        position_t t2 = after_e4;
        move_t line2[2];
        line2[0] = get_move(&t2, "e7e5"); do_move(&t2, line2[0]);
        line2[1] = get_move(&t2, "g1f3");
        memset(buf, 0, sizeof(buf));
        write_move_line(buf, &after_e4, line2, 2);
        CHECK_STR(buf, "1... e5 2. Nf3 ");
    }
}

// ---------------- PGN reading ----------------

static void check_pgn_move_roundtrip(const char* fen){
    position_t pos = from_fen(fen);
    move_t moves[MAX_MOVES];
    i32 n = get_moves(&pos, moves, true);
    for(i32 i = 0; i < n; i++){
        std::string text = pgn_of(&pos, moves[i]);
        bool error = true;
        move_t parsed = pgn_build_move((char*)text.c_str(), (i32)text.size(), &pos, pos.blacks_turn, &error);
        if(error || parsed != moves[i]) printf("    san roundtrip failed for \"%s\" in %s\n", text.c_str(), fen);
        CHECK(!error);
        CHECK_EQ(parsed, moves[i]);
    }
}

TEST(pgn_read, san_roundtrip_for_every_legal_move){
    check_pgn_move_roundtrip("rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1");
    check_pgn_move_roundtrip("r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq - 0 1");
    check_pgn_move_roundtrip("r3k2r/Pppp1ppp/1b3nbN/nP6/BBP1P3/q4N2/Pp1P2PP/R2Q1RK1 w kq - 0 1");
    check_pgn_move_roundtrip("r3k2r/Pppp1ppp/1b3nbN/nP6/BBP1P3/q4N2/Pp1P2PP/R2Q1RK1 b kq - 0 1");
    check_pgn_move_roundtrip("rnbqkbnr/pppp1ppp/8/4p3/4P3/8/PPPP1PPP/RNBQKBNR w KQkq e6 0 2");
    check_pgn_move_roundtrip("7k/8/8/8/8/Q7/8/Q1Q1K3 w - - 0 1");
    check_pgn_move_roundtrip("4k3/8/8/R7/8/8/7K/R7 w - - 0 1");
}

TEST(pgn_read, rejects_and_ignores){
    { // rejects_illegal_or_empty_input
        position_t pos = start_pos();
        bool error = false;
        pgn_build_move((char*)"Ke5", 3, &pos, false, &error);
        CHECK(error);
        pgn_build_move((char*)"e5", 2, &pos, false, &error);
        CHECK(error);
        pgn_build_move((char*)"", 0, &pos, false, &error);
        CHECK(error);
        pgn_build_move((char*)"Nf6", 3, &pos, false, &error); // black square for white's knight
        CHECK(error);
        pgn_build_move((char*)"e4", 2, &pos, false, &error);
        CHECK(!error);
    }
    { // ignores_check_markers
        position_t pos = from_fen("rnbqkbnr/ppppp1pp/8/5p2/4P3/8/PPPP1PPP/RNBQKBNR w KQkq f6 0 2");
        bool error = true;
        move_t with_plus = pgn_build_move((char*)"Qh5+", 4, &pos, false, &error);
        CHECK(!error);
        CHECK_EQ(with_plus, get_move(&pos, "d1h5"));
    }
    { // piece_letters
        CHECK_EQ(pgn_to_piece('N'), KNIGHT);
        CHECK_EQ(pgn_to_piece('B'), BISHOP);
        CHECK_EQ(pgn_to_piece('R'), ROOK);
        CHECK_EQ(pgn_to_piece('Q'), QUEEN);
        CHECK_EQ(pgn_to_piece('K'), KING);
        CHECK_EQ(pgn_to_piece('O'), KING);
        CHECK_EQ(pgn_to_piece('e'), PAWN);
    }
}

TEST(pgn_read, game_texts){
    { // plays_a_full_game_text
        position_t pos = parse_pgn((char*)"1. e4 e5 2. Nf3 Nc6 3. Bb5 a6", test_do_move);
        CHECK_STR(fen_of(&pos), "r1bqkbnr/1ppp1ppp/p1n5/1B2p3/4P3/5N2/PPPP1PPP/RNBQK2R w KQkq - 0 4");
    }
    { // castling_and_promotion_text
        position_t pos = parse_pgn((char*)"1. e4 e5 2. Nf3 Nc6 3. Bc4 Bc5 4. O-O Nf6 5. d3 O-O", test_do_move);
        CHECK_STR(fen_state_of(&pos), "r1bq1rk1/pppp1ppp/2n2n2/2b1p3/2B1P3/3P1N2/PPP2PPP/RNBQ1RK1 w - -");
        CHECK_EQ(pos.turns_passed, 10);
    }
    { // halfmove_clock_is_kept
        position_t pos = parse_pgn((char*)"1. e4 e5 2. Nf3 Nc6 3. Bc4 Bc5 4. O-O Nf6 5. d3 O-O", test_do_move);
        CHECK_EQ(pos.halfmove_clock, 1);
    }
}

TEST(pgn_read, keeps_the_repetition_history_of_the_played_moves){
    position_t pos = parse_pgn((char*)"1. Nf3 Nf6 2. Ng1 Ng8", test_do_move);
    CHECK_EQ(pos.history_count, 4);
    CHECK_EQ(pos.halfmove_clock, 4);
    CHECK_EQ(repetition_count(&pos), 2);
    position_t again = parse_pgn((char*)"1. Nf3 Nf6 2. Ng1 Ng8 3. Nf3 Nf6 4. Ng1 Ng8", test_do_move);
    CHECK(is_threefold_repetition(&again));
}

TEST(pgn_read, mate_and_invalid_input){
    { // scholars_mate_with_markers
        position_t pos = parse_pgn((char*)"1. e4 e5 2. Qh5 Nc6 3. Bc4 Nf6 4. Qxf7#", test_do_move);
        CHECK(is_checkmate(&pos));
    }
    { // stops_at_an_invalid_move_and_keeps_the_valid_prefix
        position_t pos = parse_pgn((char*)"1. e4 e5 2. Ke5 Nc6", test_do_move);
        CHECK_STR(fen_of(&pos), "rnbqkbnr/pppp1ppp/8/4p3/4P3/8/PPPP1PPP/RNBQKBNR w KQkq e6 0 2");
    }
    { // empty_text_gives_the_start_position
        position_t pos = parse_pgn((char*)"", test_do_move);
        position_t start = start_pos();
        CHECK_STR(fen_of(&pos), fen_of(&start));
    }
}

TEST(pgn_read, pgn_written_by_the_engine_is_read_back){
    position_t pos = start_pos();
    move_t played[40];
    i32 count = 0;
    u64 rng = 99;
    for(i32 i = 0; i < 40; i++){
        move_t moves[MAX_MOVES];
        i32 n = get_moves(&pos, moves, true);
        if(n == 0) break;
        played[count] = moves[test_random(&rng) % n];
        do_move(&pos, played[count]);
        count++;
    }
    position_t start = start_pos();
    std::string text = moves_to_pgn(&start, played, count);
    position_t reread = parse_pgn((char*)text.c_str(), test_do_move);
    CHECK_STR(fen_state_of(&reread), fen_state_of(&pos));
}

