#pragma once

#include "test_helpers.h"

// ---------------- do_move bookkeeping ----------------

TEST(do_move, captures_and_promotions){
    { // capture_removes_the_victim
        position_t pos = from_fen("4k3/8/8/3p4/4P3/8/8/4K3 w - - 0 1");
        CHECK(play(&pos, "e4d5"));
        CHECK_EQ(bit_count(pos.colors[CBLACK]), 1); // only the king left
        CHECK_EQ_U64(pos.pieces[PAWN], bb("d5"));
        CHECK_EQ(pos.pieces_in_squares[sq("d5")], PAWN);
        CHECK_EQ(pos.pieces_in_squares[sq("e4")], EMPTY_PIECE);
        CHECK(position_is_consistent(&pos));
    }
    { // promotion_replaces_the_pawn
        position_t pos = from_fen("8/P7/8/8/8/4k3/8/7K w - - 0 1");
        CHECK(play(&pos, "a7a8q"));
        CHECK_EQ_U64(pos.pieces[PAWN], 0);
        CHECK_EQ_U64(pos.pieces[QUEEN], bb("a8"));
        CHECK_EQ(pos.pieces_in_squares[sq("a8")], QUEEN);
        CHECK(position_is_consistent(&pos));

        position_t under = from_fen("8/P7/8/8/8/4k3/8/7K w - - 0 1");
        CHECK(play(&under, "a7a8n"));
        CHECK_EQ_U64(under.pieces[KNIGHT], bb("a8"));
        CHECK(position_is_consistent(&under));
    }
    { // capture_promotion
        position_t pos = from_fen("n6k/1P6/8/8/8/8/8/K7 w - - 0 1");
        CHECK(play(&pos, "b7a8q"));
        CHECK_EQ_U64(pos.pieces[KNIGHT], 0);
        CHECK_EQ_U64(pos.pieces[QUEEN], bb("a8"));
        CHECK_EQ(bit_count(pos.colors[CBLACK]), 1);
        CHECK(position_is_consistent(&pos));
    }
}

TEST(do_move, counters){
    { // turn_and_counters
        position_t pos = start_pos();
        CHECK_EQ(pos.turns_passed, 0);
        CHECK(play(&pos, "g1f3"));
        CHECK(pos.blacks_turn);
        CHECK_EQ(pos.turns_passed, 1);
        CHECK_EQ(pos.halfmove_clock, 1);
        CHECK(play(&pos, "g8f6"));
        CHECK_EQ(pos.halfmove_clock, 2);
        CHECK(play(&pos, "e2e4"));
        CHECK_EQ(pos.halfmove_clock, 0); // pawn move
        CHECK_EQ(pos.history_count, 3);
    }
    { // capture_resets_halfmove_clock
        position_t pos = from_fen("4k3/8/8/3n4/8/2N5/8/4K3 w - - 0 30");
        pos.halfmove_clock = 17;
        CHECK_EQ(pos.halfmove_clock, 17);
        CHECK(play(&pos, "c3d5"));
        CHECK_EQ(pos.halfmove_clock, 0);
    }
}

TEST(do_move, lazy_move){
    { // lazy_move_defers_setup_until_ensure_setup
        position_t pos = start_pos();
        move_t move = get_move(&pos, "e2e4");
        do_move_lazy(&pos, move);
        CHECK(pos.full_setup_pending);
        CHECK(position_is_consistent(&pos));
        CHECK(derived_state_matches_rebuild(&pos));
        CHECK(!pos.full_setup_pending);
    }
    { // lazy_move_still_knows_about_check
        position_t pos = from_fen("4k3/8/8/8/8/8/4R3/4K3 w - - 0 1");
        do_move_lazy(&pos, get_move(&pos, "e2e7"));
        CHECK(in_check(&pos));
        CHECK(is_checkmate(&pos) == false); // king can still step aside
    }
}

TEST(do_move, restoring_a_copy_undoes_a_move){
    position_t pos = from_fen("r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq - 0 1");
    position_t saved = pos;
    move_t moves[MAX_MOVES];
    i32 n = get_moves(&pos, moves, true);
    for(i32 i = 0; i < n; i++){
        do_move_lazy(&pos, moves[i]);
        pos = saved;
        CHECK_EQ(memcmp(&pos, &saved, sizeof(position_t)), 0);
    }
}

TEST(do_move, null_move){
    position_t pos = from_fen("4k3/8/8/3pP3/8/8/8/4K3 w - d6 5 1");
    u64 hash = pos.hash;
    do_null_move(&pos);
    CHECK(pos.blacks_turn);
    CHECK_EQ_U64(pos.enpassantable, 0);
    CHECK_EQ(pos.halfmove_clock, 0);
    CHECK(pos.hash != hash);
    CHECK_EQ(pos.history_count, 1);
    ensure_setup(&pos);
    CHECK(position_is_consistent(&pos));

    position_t plain = from_fen("4k3/8/8/8/8/8/8/4K3 w - - 0 1");
    u64 plain_hash = plain.hash;
    do_null_move(&plain);
    do_null_move(&plain);
    CHECK_EQ_U64(plain.hash, plain_hash); // two passes restore the key
}

// ---------------- incremental state vs rebuilt state ----------------

static void random_playouts(const char* fen, i32 games, i32 plies, u64 seed){
    u64 rng = seed;
    for(i32 g = 0; g < games; g++){
        position_t pos = from_fen(fen);
        for(i32 ply = 0; ply < plies; ply++){
            move_t moves[MAX_MOVES];
            i32 n = get_moves(&pos, moves, true);
            if(n == 0) break;
            move_t move = moves[test_random(&rng) % n];
            if(ply & 1) do_move_lazy(&pos, move);
            else        do_move(&pos, move);

            if(!position_is_consistent(&pos)){
                printf("    inconsistent position in game %d ply %d: %s\n", g, ply, position_to_fen(&pos));
                CHECK(false);
                return;
            }
            if(!derived_state_matches_rebuild(&pos)){
                printf("    derived state differs from rebuild in game %d ply %d: %s\n", g, ply, position_to_fen(&pos));
                CHECK(false);
                return;
            }
        }
    }
}

TEST(playout, random_games_from_start){
    random_playouts("rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1", 120, 120, 1);
}
TEST(playout, random_games_from_kiwipete){
    random_playouts("r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq - 0 1", 120, 80, 2);
}
TEST(playout, random_games_from_promotion_heavy_position){
    random_playouts("r3k2r/Pppp1ppp/1b3nbN/nP6/BBP1P3/q4N2/Pp1P2PP/R2Q1RK1 w kq - 0 1", 120, 80, 3);
}

TEST(playout, hash_properties){
    { // hash_is_path_independent
        position_t a = start_pos(), b = start_pos();
        play_all(&a, "g1f3 g8f6 b1c3 b8c6");
        play_all(&b, "b1c3 b8c6 g1f3 g8f6");
        CHECK_EQ_U64(a.hash, b.hash);
        CHECK_STR(fen_of(&a), fen_of(&b));
    }
    { // hash_differs_for_different_positions
        position_t a = start_pos(), b = start_pos();
        play_all(&a, "e2e4");
        play_all(&b, "d2d4");
        CHECK(a.hash != b.hash);
        CHECK(a.hash != start_pos().hash);
    }
}

// ---------------- repetition and draws ----------------

TEST(draw, repetition_basics){
    { // repetition_counting
        position_t pos = start_pos();
        CHECK_EQ(repetition_count(&pos), 1);
        play_all(&pos, "g1f3 g8f6 f3g1 f6g8");
        CHECK_EQ(repetition_count(&pos), 2);
        CHECK(!is_threefold_repetition(&pos));
        play_all(&pos, "g1f3 g8f6 f3g1 f6g8");
        CHECK_EQ(repetition_count(&pos), 3);
        CHECK(is_threefold_repetition(&pos));
        CHECK(is_draw(&pos));
    }
    { // different_side_to_move_is_not_a_repetition
        position_t pos = start_pos();
        play_all(&pos, "g1f3 g8f6 f3g1");
        CHECK_EQ(repetition_count(&pos), 1);
    }
    { // history_reset_on_new_position
        position_t pos = start_pos();
        play_all(&pos, "g1f3 g8f6");
        position_t fresh = start_pos();
        CHECK_EQ(fresh.history_count, 0);
        CHECK_EQ(fresh.halfmove_clock, 0);
        CHECK_EQ_U64(position_history[0], fresh.hash);
    }
}

TEST(draw, repetition_is_counted_after_an_irreversible_move){
    position_t pos = start_pos();
    play_all(&pos, "g1f3 g8f6 f3g1 f6g8 e2e4 e7e5");
    CHECK_EQ(repetition_count(&pos), 1);
    // the en passant square of the double pushes makes the next two positions differ, then it repeats
    play_all(&pos, "g1f3 g8f6 f3g1 f6g8 g1f3 g8f6 f3g1 f6g8");
    CHECK_EQ(pos.halfmove_clock, 8);
    CHECK_EQ(repetition_count(&pos), 2);
    CHECK(!is_threefold_repetition(&pos));
    play_all(&pos, "g1f3 g8f6 f3g1 f6g8");
    CHECK_EQ(repetition_count(&pos), 3);
    CHECK(is_threefold_repetition(&pos));
}

TEST(draw, search_treats_one_repetition_inside_the_tree_as_draw){
    position_t pos = start_pos();
    play_all(&pos, "g1f3 g8f6 f3g1 f6g8");
    CHECK(has_repeated(&pos, 0));  // repeated position is inside the searched tree
    CHECK(!has_repeated(&pos, 5)); // before the tree start it needs a third occurrence
    CHECK(has_repeated_ply(&pos, 4));
}

TEST(draw, fifty_move_rule){
    position_t pos = from_fen("4k3/8/8/8/8/8/8/4K2R w - - 0 80");
    pos.halfmove_clock = 98;
    CHECK(!is_fifty_move_draw(&pos));
    CHECK(play(&pos, "h1h2"));
    CHECK_EQ(pos.halfmove_clock, 99);
    CHECK(!is_fifty_move_draw(&pos));
    CHECK(play(&pos, "e8d8"));
    CHECK_EQ(pos.halfmove_clock, 100);
    CHECK(is_fifty_move_draw(&pos));
    CHECK(is_draw(&pos));
}

