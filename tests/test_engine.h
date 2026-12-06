#pragma once

#include "test_helpers.h"

#include <chrono>
#include <thread>

static search_limits_t depth_limit(i32 depth){
    search_limits_t limits = { 0, 0, depth }; // nodes, milliseconds, depth
    return limits;
}

// ---------------- evaluation tables ----------------

TEST(eval_tables, mirrored_tables){
    { // white_and_black_tables_mirror_each_other
        for(piece_t p = PIECE_FROM; p < PIECE_MAX; p++){
            for(i32 i = 0; i < 64; i++){
                CHECK_EQ(piece_values_table_mg[CWHITE][p][i], piece_values_table_mg[CBLACK][p][whites_index(i)]);
                CHECK_EQ(piece_values_table_eg[CWHITE][p][i], piece_values_table_eg[CBLACK][p][whites_index(i)]);
            }
        }
        for(i32 i = 0; i < 64; i++){
            CHECK_EQ(passed_pawn_increase[CWHITE][i], passed_pawn_increase[CBLACK][whites_index(i)]);
        }
    }
    { // whites_index_flips_the_rank
        CHECK_EQ(whites_index(sq("a1")), sq("a8"));
        CHECK_EQ(whites_index(sq("e4")), sq("e5"));
        CHECK_EQ(whites_index(whites_index(17)), 17);
    }
}

TEST(eval_tables, piece_value_is_material_plus_square_bonus){
    // knight on a corner is worse than in the centre
    CHECK(piece_values_table_mg[CWHITE][KNIGHT][sq("a1")] < piece_values_table_mg[CWHITE][KNIGHT][sq("e4")]);
    CHECK(piece_values_table_mg[CBLACK][KNIGHT][sq("a8")] < piece_values_table_mg[CBLACK][KNIGHT][sq("e5")]);
    // material ordering
    CHECK(piece_values_mg[QUEEN] > piece_values_mg[ROOK]);
    CHECK(piece_values_mg[ROOK] > piece_values_mg[BISHOP]);
    CHECK(piece_values_mg[KNIGHT] > piece_values_mg[PAWN]);
}

TEST(eval_tables, passed_pawn_masks){
    u64 white_e4 = passed_pawn_masks[CWHITE][sq("e4")];
    CHECK_EQ_U64(white_e4, (FILE_D | FILE_E | FILE_F) & (RANK_5 | RANK_6 | RANK_7 | RANK_8));
    u64 black_e5 = passed_pawn_masks[CBLACK][sq("e5")];
    CHECK_EQ_U64(black_e5, (FILE_D | FILE_E | FILE_F) & (RANK_1 | RANK_2 | RANK_3 | RANK_4));
    u64 white_a2 = passed_pawn_masks[CWHITE][sq("a2")];
    CHECK_EQ_U64(white_a2, (FILE_A | FILE_B) & (RANK_3 | RANK_4 | RANK_5 | RANK_6 | RANK_7 | RANK_8));
}

// ---------------- static evaluation ----------------

TEST(eval, symmetry){
    { // start_position_is_balanced
        position_t pos = start_pos();
        CHECK_EQ(evaluate_relative(&pos), 0);
    }
    { // symmetric_under_color_mirroring
        const char* fens[] = {
            "r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq - 0 1",
            "8/2p5/3p4/KP5r/1R3p1k/8/4P1P1/8 w - - 0 1",
            "r3k2r/Pppp1ppp/1b3nbN/nP6/BBP1P3/q4N2/Pp1P2PP/R2Q1RK1 w kq - 0 1",
            "rnbq1k1r/pp1Pbppp/2p5/8/2B5/8/PPP1NnPP/RNBQK2R w KQ - 1 8",
            "4k3/8/8/8/8/8/4P3/4K3 w - - 0 1",
        };
        for(const char* fen : fens){
            position_t a = from_fen(fen);
            std::string mirrored = mirror_fen(fen);
            position_t b = from_fen(mirrored.c_str());
            CHECK_EQ(evaluate_relative(&a), evaluate_relative(&b));
        }
    }
}

TEST(eval, extra_material_is_good_for_its_owner){
    position_t white_up = from_fen("4k3/8/8/8/8/8/8/3QK3 w - - 0 1");
    CHECK(evaluate_relative(&white_up) > 500);
    position_t black_to_move = from_fen("4k3/8/8/8/8/8/8/3QK3 b - - 0 1");
    CHECK(evaluate_relative(&black_to_move) < -500);
}

TEST(eval, passed_pawns){
    { // passed_pawn_is_worth_more_than_a_blocked_pawn_in_the_endgame
        position_t passed = from_fen("4k3/8/8/4P3/8/8/8/4K3 w - - 0 1");
        position_t blocked = from_fen("8/4p3/8/4P3/8/8/8/K3k3 w - - 0 1");
        // same pawn, but in the second position black has a pawn in front of it
        CHECK(evaluate_relative(&passed) > evaluate_relative(&blocked));
    }
    { // advanced_passed_pawn_scores_higher
        position_t far = from_fen("4k3/8/8/8/8/4P3/8/4K3 w - - 0 1");
        position_t near = from_fen("4k3/4P3/8/8/8/8/8/4K3 w - - 0 1");
        CHECK(evaluate_relative(&near) > evaluate_relative(&far));
    }
}

TEST(eval, halfmove_clock_pulls_the_score_towards_zero){
    position_t fresh = from_fen("4k3/8/8/8/8/8/8/3QK3 w - - 0 1");
    position_t stale = from_fen("4k3/8/8/8/8/8/8/3QK3 w - - 0 80");
    stale.halfmove_clock = 100;
    i32 a = evaluate_relative(&fresh), b = evaluate_relative(&stale);
    CHECK(b < a);
    CHECK(b > 0);
}

// ---------------- move ordering ----------------

TEST(ordering, move_scores){
    { // mvv_lva
        move_t pawn_takes_queen = create_move(false, 0, 1, CAPTURE, PAWN, 0, QUEEN);
        move_t queen_takes_pawn = create_move(false, 0, 1, CAPTURE, QUEEN, 0, PAWN);
        move_t pawn_takes_pawn  = create_move(false, 0, 1, CAPTURE, PAWN, 0, PAWN);
        move_t quiet            = create_move(false, 0, 1, MOVE, KNIGHT, 0, 0);
        CHECK(score_move(pawn_takes_queen) > score_move(queen_takes_pawn));
        CHECK(score_move(pawn_takes_pawn) > score_move(queen_takes_pawn));
        CHECK(score_move(queen_takes_pawn) > score_move(quiet));
    }
    { // promotion_order
        move_t q = create_move(false, 48, 56, PROMOTION, PAWN, QUEEN, 0);
        move_t r = create_move(false, 48, 56, PROMOTION, PAWN, ROOK, 0);
        move_t n = create_move(false, 48, 56, PROMOTION, PAWN, KNIGHT, 0);
        move_t b = create_move(false, 48, 56, PROMOTION, PAWN, BISHOP, 0);
        CHECK(score_move(q) > score_move(r));
        CHECK(score_move(r) > score_move(n));
        CHECK(score_move(n) > score_move(b));
        CHECK(score_move(q) > 0);
        CHECK(score_move(n) < 0);
    }
    { // quiet_classification
        CHECK(move_is_quiet(create_move(false, 0, 1, MOVE, KNIGHT, 0, 0)));
        CHECK(move_is_quiet(create_move(false, 8, 16, PUSH, PAWN, 0, 0)));
        CHECK(move_is_quiet(create_move(false, 8, 24, DOUBLE_PUSH, PAWN, 16, 0)));
        CHECK(move_is_quiet(create_move(false, 4, 6, CASTLING, KING, 7, 5)));
        CHECK(!move_is_quiet(create_move(false, 0, 1, CAPTURE, ROOK, 0, PAWN)));
        CHECK(!move_is_quiet(create_move(false, 24, 17, ENPASSANT, PAWN, 25, PAWN)));
        CHECK(!move_is_quiet(create_move(false, 48, 56, PROMOTION, PAWN, QUEEN, 0)));
    }
}

TEST(ordering, search_move_score_tiers){
    memset(&search_state, 0, sizeof(search_state));
    move_t tt      = create_move(false, 1, 2, MOVE, KNIGHT, 0, 0);
    move_t k1      = create_move(false, 3, 4, MOVE, KNIGHT, 0, 0);
    move_t k2      = create_move(false, 5, 6, MOVE, KNIGHT, 0, 0);
    move_t quiet   = create_move(false, 7, 8, MOVE, KNIGHT, 0, 0);
    move_t capture = create_move(false, 9, 10, CAPTURE, PAWN, 0, PAWN);
    search_state.killers[3][0] = k1;
    search_state.killers[3][1] = k2;
    search_state.history[CWHITE][7][8] = 123;

    CHECK_EQ(score_search_move(tt, tt, 3), TT_MOVE_VALUE);
    CHECK_EQ(score_search_move(k1, tt, 3), KILLER_1_VALUE);
    CHECK_EQ(score_search_move(k2, tt, 3), KILLER_2_VALUE);
    CHECK_EQ(score_search_move(quiet, tt, 3), 123);
    CHECK(score_search_move(capture, tt, 3) > KILLER_1_VALUE);
    CHECK(score_search_move(tt, tt, 3) > score_search_move(capture, tt, 3));
    CHECK(KILLER_1_VALUE > KILLER_2_VALUE && KILLER_2_VALUE > MAX_HISTORY_VALUE);
}

TEST(ordering, pick_move_selects_best_remaining){
    move_t moves[3] = { 10, 20, 30 };
    i32 scores[3]   = { 1, 5, 3 };
    CHECK_EQ(pick_move(moves, scores, 0, 3), 20);
    CHECK_EQ(moves[0], 20);
    CHECK_EQ(scores[0], 5);
    CHECK_EQ(pick_move(moves, scores, 1, 3), 30);
    CHECK_EQ(pick_move(moves, scores, 2, 3), 10);
}

TEST(ordering, cutoff_heuristics){
    { // quiet_cutoff_updates_killers_and_history
        memset(&search_state, 0, sizeof(search_state));
        move_t a = create_move(false, 1, 2, MOVE, KNIGHT, 0, 0);
        move_t b = create_move(false, 3, 4, MOVE, KNIGHT, 0, 0);
        move_t tried[2] = { b, a };
        quiet_cutoff(a, 2, 5, tried, 2);
        CHECK_EQ(search_state.killers[2][0], a);
        CHECK(search_state.history[CWHITE][1][2] > 0);   // rewarded
        CHECK(search_state.history[CWHITE][3][4] < 0);   // punished
        quiet_cutoff(b, 2, 5, tried, 2);
        CHECK_EQ(search_state.killers[2][0], b);
        CHECK_EQ(search_state.killers[2][1], a);
        quiet_cutoff(b, 2, 5, tried, 2);                 // same killer again keeps both slots
        CHECK_EQ(search_state.killers[2][0], b);
        CHECK_EQ(search_state.killers[2][1], a);
    }
    { // history_stays_bounded
        memset(&search_state, 0, sizeof(search_state));
        move_t m = create_move(false, 1, 2, MOVE, KNIGHT, 0, 0);
        for(i32 i = 0; i < 1000; i++) update_history(m, 100000);
        CHECK(search_state.history[CWHITE][1][2] <= MAX_HISTORY_VALUE);
        CHECK(search_state.history[CWHITE][1][2] > MAX_HISTORY_VALUE / 2);
        for(i32 i = 0; i < 1000; i++) update_history(m, -100000);
        CHECK(search_state.history[CWHITE][1][2] >= -MAX_HISTORY_VALUE);
        CHECK(search_state.history[CWHITE][1][2] < 0);
    }
}

// ---------------- transposition table ----------------

TEST(tt, mate_score_conversion){
    { // mate_scores_are_made_node_relative
        i32 mate_in_5 = MATE_VALUE - 5;
        CHECK_EQ(score_to_tt(mate_in_5, 3), MATE_VALUE - 2);
        CHECK_EQ(score_from_tt(score_to_tt(mate_in_5, 3), 3), mate_in_5);
        CHECK_EQ(score_from_tt(score_to_tt(-mate_in_5, 7), 7), -mate_in_5);
        CHECK_EQ(score_to_tt(150, 9), 150);
        CHECK_EQ(score_from_tt(-300, 9), -300);
        for(i32 ply = 0; ply < 50; ply++){
            CHECK_EQ(score_from_tt(score_to_tt(MATE_BOUND_VALUE + 3, ply), ply), MATE_BOUND_VALUE + 3);
        }
    }
    { // mate_scores_survive_a_store_and_load_at_a_different_ply
        clear_tt();
        write_tt(0x77, 0, MATE_VALUE - 6, 4, TT_EXACT, 2);   // mate found 4 plies below ply 2
        transposition_t* e = read_tt(0x77);
        CHECK(e != NULL);
        if(e) CHECK_EQ(score_from_tt(e->score, 5), MATE_VALUE - 9); // reached at ply 5 it takes 3 plies more
    }
}

TEST(tt, store_and_load){
    { // write_then_read
        clear_tt();
        u64 hash = 0xABCDEF0123456789ULL;
        move_t m = create_move(false, 12, 28, DOUBLE_PUSH, PAWN, 20, 0);
        CHECK(read_tt(hash) == NULL);
        write_tt(hash, m, 77, 6, TT_EXACT, 2);
        transposition_t* e = read_tt(hash);
        CHECK(e != NULL);
        if(e){
            CHECK_EQ(e->move, m);
            CHECK_EQ(e->score, 77);
            CHECK_EQ(e->depth, 6);
            CHECK_EQ(e->flag, TT_EXACT);
        }
    }
    { // depth_is_clamped_to_a_byte
        clear_tt();
        write_tt(0x55, 0, 0, 1000, TT_EXACT, 0);
        transposition_t* e = read_tt(0x55);
        CHECK(e != NULL);
        if(e) CHECK_EQ(e->depth, 255);
    }
    { // clear_empties_the_table
        write_tt(0x99, 0, 0, 1, TT_EXACT, 0);
        clear_tt();
        CHECK(read_tt(0x99) == NULL);
    }
}

TEST(tt, same_slot_entries_replace_each_other){
    clear_tt();
    u64 first = 0x1234;
    u64 second = first + TRANSPOSITION_TABLE_SIZE; // same index, different key
    write_tt(first, 1, 10, 3, TT_LOWER, 0);
    write_tt(second, 2, 20, 3, TT_UPPER, 0);
    CHECK(read_tt(first) == NULL);
    transposition_t* e = read_tt(second);
    CHECK(e != NULL);
    if(e) CHECK_EQ(e->score, 20);
}

// ---------------- search ----------------

TEST(search, finds_mate_in_one_for_white){
    reset_engine();
    position_t pos = from_fen("6k1/5ppp/8/8/8/8/5PPP/R5K1 w - - 0 1");
    search_result_t res = search_position(&pos, depth_limit(4));
    CHECK_STR(pgn_of(&pos, res.move), "Ra8#");
    CHECK_EQ(res.score, MATE_VALUE - 1);
}

TEST(search, finds_mate_in_one_for_black){
    reset_engine();
    position_t pos = from_fen("rnbqkbnr/pppp1ppp/8/4p3/6P1/5P2/PPPPP2P/RNBQKBNR b KQkq - 0 2");
    search_result_t res = search_position(&pos, depth_limit(4));
    CHECK_STR(pgn_of(&pos, res.move), "Qh4#");
    CHECK_EQ(res.score, MATE_VALUE - 1);
}

TEST(search, wins_a_hanging_queen){
    reset_engine();
    position_t pos = from_fen("6k1/8/8/8/3q4/8/8/3RK3 w - - 0 1");
    search_result_t res = search_position(&pos, depth_limit(4));
    CHECK_STR(pgn_of(&pos, res.move), "Rxd4");
    CHECK(res.score > 300); // wins a queen for nothing, leaving a rook against a bare king
}

TEST(search, no_legal_moves_gives_no_move){
    reset_engine();
    position_t stalemate = from_fen("7k/5Q2/6K1/8/8/8/8/8 b - - 0 1");
    search_result_t res = search_position(&stalemate, depth_limit(3));
    CHECK_EQ(res.move, 0);

    position_t mated = from_fen("rnb1kbnr/pppp1ppp/8/4p3/6Pq/5P2/PPPPP2P/RNBQKBNR w KQkq - 1 3");
    CHECK(is_checkmate(&mated));
    res = search_position(&mated, depth_limit(3));
    CHECK_EQ(res.move, 0);
}

TEST(search, result_is_legal_at_depth){
    { // depth_limit_is_respected
        reset_engine();
        position_t pos = start_pos();
        search_result_t res = search_position(&pos, depth_limit(3));
        CHECK_EQ(res.depth, 3);
        CHECK(res.nodes > 0);
        CHECK(res.move != 0);
        CHECK(can_play_move(&pos, res.move));
    }
    { // result_move_is_always_legal
        const char* fens[] = {
            "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1",
            "r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq - 0 1",
            "8/2p5/3p4/KP5r/1R3p1k/8/4P1P1/8 w - - 0 1",
            "r3k2r/Pppp1ppp/1b3nbN/nP6/BBP1P3/q4N2/Pp1P2PP/R2Q1RK1 b kq - 0 1",
        };
        for(const char* fen : fens){
            reset_engine();
            position_t pos = from_fen(fen);
            search_result_t res = search_position(&pos, depth_limit(3));
            CHECK(res.move != 0);
            CHECK(can_play_move(&pos, res.move));
        }
    }
}

TEST(search, pv_is_a_legal_line_starting_with_the_best_move){
    reset_engine();
    position_t pos = from_fen("r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq - 0 1");
    search_result_t res = search_position(&pos, depth_limit(4));
    CHECK(res.pv_length >= 1);
    CHECK(res.pv_length <= RESULT_PV_MAX_LENGTH);
    CHECK_EQ(res.pv[0], res.move);
    position_t walk = pos;
    for(i32 i = 0; i < res.pv_length; i++){
        CHECK(can_play_move(&walk, res.pv[i]));
        if(!can_play_move(&walk, res.pv[i])) break;
        do_move(&walk, res.pv[i]);
    }
}

TEST(search, deterministic_and_pure){
    { // is_deterministic_for_a_fixed_depth
        position_t pos = from_fen("r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq - 0 1");
        reset_engine();
        search_result_t a = search_position(&pos, depth_limit(4));
        reset_engine();
        search_result_t b = search_position(&pos, depth_limit(4));
        CHECK_EQ(a.move, b.move);
        CHECK_EQ(a.score, b.score);
        CHECK_EQ((long long)a.nodes, (long long)b.nodes);
    }
    { // does_not_modify_the_root_position
        reset_engine();
        position_t pos = from_fen("r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq - 0 1");
        position_t before = pos;
        search_position(&pos, depth_limit(3));
        CHECK_EQ(memcmp(&before, &pos, sizeof(position_t)), 0);
    }
}

TEST(search, limits_stop_the_search){
    { // node_limit_stops_the_search
        reset_engine();
        position_t pos = start_pos();
        search_limits_t limits = { 20000, 0, 0 };
        search_result_t res = search_position(&pos, limits);
        CHECK(res.move != 0);
        CHECK(res.nodes >= 20000);
        CHECK(res.nodes < 2000000); // stops soon after the limit, checked every few thousand nodes
    }
    { // time_limit_stops_the_search
        reset_engine();
        position_t pos = start_pos();
        search_limits_t limits = { 0, 100, 0 };
        auto begin = std::chrono::steady_clock::now();
        search_result_t res = search_position(&pos, limits);
        auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - begin).count();
        CHECK(res.move != 0);
        CHECK(elapsed < 3000);
        CHECK(res.time_ms >= 100);
    }
}

// ---------------- search thread API ----------------

static bool wait_for_search(i32 timeout_ms){
    auto begin = std::chrono::steady_clock::now();
    while(is_search_running()){
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
        auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - begin).count();
        if(elapsed > timeout_ms) return false;
    }
    return true;
}

TEST(search_thread, runs_to_completion_and_publishes_a_result){
    reset_engine();
    position_t pos = start_pos();
    start_search(&pos, depth_limit(4));
    CHECK(wait_for_search(20000));
    stop_search(); // joins the finished thread
    search_result_t res = poll_current_result();
    CHECK(res.move != 0);
    CHECK(can_play_move(&pos, res.move));
    CHECK_EQ(res.depth, 4);
    CHECK(!is_search_running());
}

TEST(search_thread, can_be_stopped_early){
    reset_engine();
    position_t pos = start_pos();
    search_limits_t limits = { 0, 30000, 50 }; // would run for 30 seconds
    start_search(&pos, limits);
    std::this_thread::sleep_for(std::chrono::milliseconds(150));
    auto begin = std::chrono::steady_clock::now();
    stop_search();
    auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - begin).count();
    CHECK(elapsed < 3000);
    CHECK(!is_search_running());
    search_result_t res = poll_current_result();
    CHECK(res.move != 0);
    CHECK(can_play_move(&pos, res.move));
}

TEST(search_thread, starting_a_new_search_replaces_the_running_one){
    reset_engine();
    position_t first = start_pos();
    search_limits_t long_limits = { 0, 30000, 50 };
    start_search(&first, long_limits);
    position_t second = from_fen("6k1/5ppp/8/8/8/8/5PPP/R5K1 w - - 0 1");
    start_search(&second, depth_limit(4));
    CHECK(wait_for_search(20000));
    stop_search();
    search_result_t res = poll_current_result();
    CHECK_STR(pgn_of(&second, res.move), "Ra8#");
}

TEST(search_thread, position_history_is_copied_to_the_search_thread){
    reset_engine();
    position_t pos = start_pos();
    play_all(&pos, "g1f3 g8f6 f3g1");
    start_search(&pos, depth_limit(3));
    CHECK(wait_for_search(20000));
    stop_search();
    search_result_t res = poll_current_result();
    CHECK(res.move != 0);
    CHECK(can_play_move(&pos, res.move));
}

TEST(search_thread, edge_cases){
    { // stop_without_a_search_is_harmless
        stop_search();
        stop_search();
        CHECK(!is_search_running());
    }
    { // engine_reset_clears_the_published_result
        reset_engine();
        search_result_t res = poll_current_result();
        CHECK_EQ(res.move, 0);
        CHECK_EQ(res.depth, 0);
    }
}

