#pragma once

#include "test_helpers.h"

// ---------------- constants and bit helpers ----------------

TEST(bits, constants){
    { // square_and_line_constants
        CHECK_EQ_U64(A1, 1ull << 0);
        CHECK_EQ_U64(H1, 1ull << 7);
        CHECK_EQ_U64(A8, 1ull << 56);
        CHECK_EQ_U64(H8, 1ull << 63);
        CHECK_EQ_U64(E4, 1ull << 28);
        for(i32 i = 0; i < 8; i++){
            CHECK_EQ(bit_count(rank_to_mask[i]), 8);
            CHECK_EQ(bit_count(file_to_mask[i]), 8);
        }
        CHECK_EQ(bit_count(EDGES), 28);
        CHECK_EQ_U64(RANK_18, RANK_1 | RANK_8);
        CHECK_EQ_U64(FILE_AB, FILE_A | FILE_B);
        CHECK_EQ_U64(FILE_GH, FILE_G | FILE_H);
        CHECK_EQ_U64(FILE_AH, FILE_A | FILE_H);
    }
    { // sq_helper_matches_board_constants
        CHECK_EQ_U64(bb("a1"), A1);
        CHECK_EQ_U64(bb("h8"), H8);
        CHECK_EQ_U64(bb("d5"), D5);
        CHECK_EQ(sq("e1"), 4);
        CHECK_EQ(sq("a8"), 56);
    }
}

TEST(bits, bit_scanning){
    { // pop_lsb_extracts_in_ascending_order
        u64 mask = (1ull << 3) | (1ull << 5) | (1ull << 63);
        CHECK_EQ(pop_lsb(&mask), 3);
        CHECK_EQ(pop_lsb(&mask), 5);
        CHECK_EQ(pop_lsb(&mask), 63);
        CHECK_EQ_U64(mask, 0);
    }
    { // mask_to_index_of_single_square
        for(i32 i = 0; i < 64; i++) CHECK_EQ(mask_to_index(1ull << i), i);
    }
}

TEST(bits, next_subset_visits_every_subset_once){
    u64 set = (1ull << 1) | (1ull << 9) | (1ull << 33) | (1ull << 60);
    std::set<u64> seen;
    u64 sub = 0;
    do{
        CHECK_EQ_U64(sub & ~set, 0);
        seen.insert(sub);
        sub = next_subset(sub, set);
    }while(sub != 0);
    CHECK_EQ((long long)seen.size(), 16);
}

TEST(bits, small_helpers){
    { // sign_macro
        CHECK_EQ(sign(-7), -1);
        CHECK_EQ(sign(0), 0);
        CHECK_EQ(sign(12), 1);
    }
    { // clamp_and_min_helpers
        CHECK_EQ(clamp((i32)5, (i32)0, (i32)10), 5);
        CHECK_EQ(clamp((i32)-5, (i32)0, (i32)10), 0);
        CHECK_EQ(clamp((i32)50, (i32)0, (i32)10), 10);
        CHECK_EQ(clamp((i64)99999, (i64)0, (i64)100), 100);
        CHECK_EQ(min((i32)3, (i32)4), 3);
        CHECK_EQ(minv(7, 2), 2);
        CHECK_EQ(maxv(7, 2), 7);
    }
}

// ---------------- move encoding ----------------

TEST(move_encoding, create_move_roundtrip){
    move_t m = create_move(true, 12, 28, DOUBLE_PUSH, PAWN, 20, 0);
    CHECK_EQ(move_get_from(m), 12);
    CHECK_EQ(move_get_to(m), 28);
    CHECK_EQ(move_get_type(m), DOUBLE_PUSH);
    CHECK_EQ(move_get_color(m), 1);
    CHECK_EQ(move_get_piece(m), PAWN);
    CHECK_EQ(move_get_spec1(m), 20);
    CHECK_EQ(move_get_spec2(m), 0);
}

TEST(move_encoding, every_field_at_its_maximum){
    move_t m = create_move(true, 63, 63, CASTLING, KING, 63, 63);
    CHECK_EQ(move_get_from(m), 63);
    CHECK_EQ(move_get_to(m), 63);
    CHECK_EQ(move_get_type(m), CASTLING);
    CHECK_EQ(move_get_color(m), 1);
    CHECK_EQ(move_get_piece(m), KING);
    CHECK_EQ(move_get_spec1(m), 63);
    CHECK_EQ(move_get_spec2(m), 63);
    CHECK((m & 0x80000000u) == 0); // 31 bit move
}

TEST(move_encoding, setters_change_only_their_field){
    { // setters_only_touch_their_field
        move_t m = create_move(false, 4, 6, CASTLING, KING, 7, 5);
        move_set_from(m, 60);
        CHECK_EQ(move_get_from(m), 60);
        CHECK_EQ(move_get_to(m), 6);
        move_set_to(m, 62);
        CHECK_EQ(move_get_to(m), 62);
        move_set_type(m, PROMOTION);
        CHECK_EQ(move_get_type(m), PROMOTION);
        move_set_color(m, 1);
        CHECK_EQ(move_get_color(m), 1);
        move_set_piece(m, PAWN);
        CHECK_EQ(move_get_piece(m), PAWN);
        move_set_spec1(m, QUEEN);
        move_set_spec2(m, KNIGHT);
        CHECK_EQ(move_get_spec1(m), QUEEN);
        CHECK_EQ(move_get_spec2(m), KNIGHT);
        CHECK_EQ(move_get_from(m), 60);
        CHECK_EQ(move_get_to(m), 62);
        CHECK_EQ(move_get_type(m), PROMOTION);
    }
    { // setters_replace_instead_of_or
        move_t m = create_move(false, 63, 63, CASTLING, KING, 63, 63);
        move_set_from(m, 1);
        move_set_to(m, 2);
        move_set_spec1(m, 3);
        move_set_spec2(m, 4);
        CHECK_EQ(move_get_from(m), 1);
        CHECK_EQ(move_get_to(m), 2);
        CHECK_EQ(move_get_spec1(m), 3);
        CHECK_EQ(move_get_spec2(m), 4);
    }
}

// ---------------- board geometry ----------------

TEST(geometry, dist_to_edge){
    CHECK_EQ(get_dist_to_edge(sq("e4"), 1), 3);
    CHECK_EQ(get_dist_to_edge(sq("e4"), -1), 4);
    CHECK_EQ(get_dist_to_edge(sq("e4"), 8), 4);
    CHECK_EQ(get_dist_to_edge(sq("e4"), -8), 3);
    CHECK_EQ(get_dist_to_edge(sq("e4"), 9), 3);
    CHECK_EQ(get_dist_to_edge(sq("a1"), 9), 7);
    CHECK_EQ(get_dist_to_edge(sq("a1"), -9), 0);
    CHECK_EQ(get_dist_to_edge(sq("a1"), 7), 0);
    CHECK_EQ(get_dist_to_edge(sq("h1"), 7), 7);
    CHECK_EQ(get_dist_to_edge(sq("h8"), -9), 7);
}

TEST(geometry, direction_between_squares){
    CHECK_EQ(get_direction(sq("a1"), sq("h8")), 9);
    CHECK_EQ(get_direction(sq("h8"), sq("a1")), -9);
    CHECK_EQ(get_direction(sq("a1"), sq("a8")), 8);
    CHECK_EQ(get_direction(sq("a8"), sq("a1")), -8);
    CHECK_EQ(get_direction(sq("a1"), sq("h1")), 1);
    CHECK_EQ(get_direction(sq("h1"), sq("a1")), -1);
    CHECK_EQ(get_direction(sq("h1"), sq("a8")), 7);
    CHECK_EQ(get_direction(sq("a8"), sq("h1")), -7);
    CHECK_EQ(get_direction(sq("a1"), sq("b3")), 0);
    CHECK_EQ(get_direction(sq("e4"), sq("e4")), 0);
}

TEST(geometry, ray_helpers){
    { // gen_ray_excludes_target
        CHECK_EQ_U64(gen_ray(sq("a1"), sq("d1")), A1 | B1 | C1);
        CHECK_EQ_U64(gen_ray(sq("d1"), sq("a1")), D1 | C1 | B1);
        CHECK_EQ_U64(gen_ray(sq("a1"), sq("c3")), A1 | B2);
        CHECK_EQ_U64(gen_ray(sq("a1"), sq("b3")), 0);
        CHECK_EQ_U64(gen_ray(sq("e4"), sq("e4")), 0);
    }
    { // rays_table_matches_gen_ray
        for(i32 a = 0; a < 64; a++){
            for(i32 b = 0; b < 64; b++){
                CHECK_EQ_U64(rays[a][b], gen_ray(a, b));
            }
        }
    }
}

TEST(geometry, lines_table){
    CHECK_EQ_U64(lines[sq("a1")][sq("h8")], 0x8040201008040201ULL);
    CHECK_EQ_U64(lines[sq("e4")][sq("e7")], FILE_E);
    CHECK_EQ_U64(lines[sq("e7")][sq("e4")], FILE_E);
    CHECK_EQ_U64(lines[sq("b2")][sq("g2")], RANK_2);
    CHECK_EQ_U64(lines[sq("a1")][sq("b3")], 0);
    // symmetric, and always contains both squares when aligned
    for(i32 a = 0; a < 64; a++){
        for(i32 b = 0; b < 64; b++){
            CHECK_EQ_U64(lines[a][b], lines[b][a]);
            if(lines[a][b]) CHECK((lines[a][b] & ((1ull << a) | (1ull << b))) == ((1ull << a) | (1ull << b)));
        }
    }
}

// ---------------- attack tables ----------------

TEST(attacks, attack_counts){
    { // leaper_attack_counts
        CHECK_EQ(bit_count(pseudo_legal_attacks[KNIGHT][sq("a1")]), 2);
        CHECK_EQ(bit_count(pseudo_legal_attacks[KNIGHT][sq("b1")]), 3);
        CHECK_EQ(bit_count(pseudo_legal_attacks[KNIGHT][sq("e4")]), 8);
        CHECK_EQ(bit_count(pseudo_legal_attacks[KING][sq("a1")]), 3);
        CHECK_EQ(bit_count(pseudo_legal_attacks[KING][sq("a4")]), 5);
        CHECK_EQ(bit_count(pseudo_legal_attacks[KING][sq("e4")]), 8);
        CHECK_EQ_U64(pseudo_legal_attacks[KNIGHT][sq("a1")], bb("b3") | bb("c2"));
    }
    { // pawn_attacks_per_color_and_edges
        CHECK_EQ_U64(pseudo_legal_attacks[WHITE_PAWN_POS][sq("e2")], bb("d3") | bb("f3"));
        CHECK_EQ_U64(pseudo_legal_attacks[BLACK_PAWN_POS][sq("e7")], bb("d6") | bb("f6"));
        CHECK_EQ_U64(pseudo_legal_attacks[WHITE_PAWN_POS][sq("a2")], bb("b3"));
        CHECK_EQ_U64(pseudo_legal_attacks[WHITE_PAWN_POS][sq("h2")], bb("g3"));
        CHECK_EQ_U64(pseudo_legal_attacks[BLACK_PAWN_POS][sq("h7")], bb("g6"));
    }
    { // slider_attack_counts_on_empty_board
        CHECK_EQ(bit_count(pseudo_legal_attacks[BISHOP][sq("e4")]), 13);
        CHECK_EQ(bit_count(pseudo_legal_attacks[BISHOP][sq("a1")]), 7);
        CHECK_EQ(bit_count(pseudo_legal_attacks[ROOK][sq("e4")]), 14);
        CHECK_EQ(bit_count(pseudo_legal_attacks[QUEEN][sq("e4")]), 27);
    }
}

TEST(attacks, attackers_table_is_the_inverse_of_attacks_table){
    i32 slots[] = { WHITE_PAWN_POS, BLACK_PAWN_POS, KNIGHT, BISHOP, ROOK, QUEEN, KING };
    for(i32 slot : slots){
        for(i32 a = 0; a < 64; a++){
            for(i32 b = 0; b < 64; b++){
                bool attacks = (pseudo_legal_attacks[slot][a] >> b) & 1;
                bool attacker = (pseudo_legal_attackers[slot][b] >> a) & 1;
                if(attacks != attacker){
                    CHECK_EQ(attacks, attacker);
                    return;
                }
            }
        }
    }
}

TEST(attacks, mask_generators){
    { // mask_generators_match_tables
        for(i32 i = 0; i < 64; i++){
            u64 m = 1ull << i;
            CHECK_EQ_U64(knights_attack(m), pseudo_legal_attacks[KNIGHT][i]);
            CHECK_EQ_U64(kings_attack(m), pseudo_legal_attacks[KING][i]);
            CHECK_EQ_U64(pawns_attack(false, m), pseudo_legal_attacks[WHITE_PAWN_POS][i]);
            CHECK_EQ_U64(pawns_attack(true, m), pseudo_legal_attacks[BLACK_PAWN_POS][i]);
        }
    }
    { // pawn_steps
        u64 empties = ~0ull;
        CHECK_EQ_U64(pawns_steps(empties, false, bb("e2")), bb("e3") | bb("e4"));
        CHECK_EQ_U64(pawns_steps(empties, true, bb("e7")), bb("e6") | bb("e5"));
        CHECK_EQ_U64(pawns_steps(empties, false, bb("e3")), bb("e4"));
        CHECK_EQ_U64(pawns_steps(empties & ~bb("e3"), false, bb("e2")), 0);
        CHECK_EQ_U64(pawns_steps(empties & ~bb("e4"), false, bb("e2")), bb("e3"));
    }
}

// ---------------- magic bitboards (also validates tables.h) ----------------

TEST(magics, table_metadata){
    { // shifts_match_mask_sizes
        for(i32 i = 0; i < 64; i++){
            CHECK_EQ(bishop_shifts[i], 64 - bit_count(bishop_masks[i]));
            CHECK_EQ(rook_shifts[i], 64 - bit_count(rook_masks[i]));
            CHECK(bit_count(bishop_masks[i]) <= 9);
            CHECK(bit_count(rook_masks[i]) <= 12);
        }
    }
    { // masks_exclude_origin_and_bishop_masks_exclude_edges
        for(i32 i = 0; i < 64; i++){
            CHECK_EQ_U64(bishop_masks[i] & (1ull << i), 0);
            CHECK_EQ_U64(rook_masks[i] & (1ull << i), 0);
            CHECK_EQ_U64(bishop_masks[i] & EDGES, 0);
        }
    }
}

TEST(magics, bishop_lookup_matches_reference_for_every_blocker_subset){
    i32 dirs[4] = { 7, 9, -9, -7 };
    for(i32 i = 0; i < 64; i++){
        u64 mask = bishop_masks[i], sub = 0;
        i32 subsets = 0;
        do{
            subsets++;
            u64 expected = gen_slider_attack(i, dirs, sub);
            if(bishop_moves(sub, i) != expected){
                CHECK_EQ_U64(bishop_moves(sub, i), expected);
                return;
            }
            sub = next_subset(sub, mask);
        }while(sub != 0);
        CHECK_EQ(subsets, 1 << bit_count(mask));
    }
}

TEST(magics, rook_lookup_matches_reference_for_every_blocker_subset){
    i32 dirs[4] = { 1, 8, -8, -1 };
    for(i32 i = 0; i < 64; i++){
        u64 mask = rook_masks[i], sub = 0;
        do{
            u64 expected = gen_slider_attack(i, dirs, sub);
            if(rook_moves(sub, i) != expected){
                CHECK_EQ_U64(rook_moves(sub, i), expected);
                return;
            }
            sub = next_subset(sub, mask);
        }while(sub != 0);
    }
}

TEST(magics, lookup_properties){
    { // lookup_ignores_blockers_outside_the_mask
        u64 noise_seed = 12345;
        for(i32 i = 0; i < 64; i++){
            for(i32 k = 0; k < 20; k++){
                u64 board = test_random(&noise_seed);
                CHECK_EQ_U64(rook_moves(board, i), rook_moves(board & rook_masks[i], i));
                CHECK_EQ_U64(bishop_moves(board, i), bishop_moves(board & bishop_masks[i], i));
            }
        }
    }
    { // slider_blocking_semantics
        // blocker is attacked but not passed
        CHECK_EQ_U64(rook_moves(bb("a4"), sq("a1")) & FILE_A, bb("a2") | bb("a3") | bb("a4"));
        CHECK_EQ_U64(bishop_moves(bb("d4"), sq("a1")), bb("b2") | bb("c3") | bb("d4"));
        CHECK_EQ_U64(rook_moves(0, sq("a1")), (FILE_A | RANK_1) & ~A1);
        CHECK_EQ_U64(queen_moves(0, sq("d4")), rook_moves(0, sq("d4")) | bishop_moves(0, sq("d4")));
    }
    { // multi_piece_attack_helpers
        u64 rooks = bb("a1") | bb("h8");
        CHECK_EQ_U64(rooks_attack(0, rooks), rook_moves(0, sq("a1")) | rook_moves(0, sq("h8")));
        u64 bishops = bb("c1") | bb("f1");
        CHECK_EQ_U64(bishops_attack(0, bishops), bishop_moves(0, sq("c1")) | bishop_moves(0, sq("f1")));
        CHECK_EQ_U64(queens_attack(0, bb("d1")), queen_moves(0, sq("d1")));
    }
}

// ---------------- zobrist ----------------

TEST(zobrist, keys_are_nonzero_and_distinct){
    std::set<u64> keys;
    for(i32 c = 0; c < CCOLOR_COUNT; c++)
        for(i32 p = PIECE_FROM; p < PIECE_MAX; p++)
            for(i32 i = 0; i < 64; i++){
                CHECK(zobrist_pieces[c][p][i] != 0);
                keys.insert(zobrist_pieces[c][p][i]);
            }
    for(i32 i = 0; i < 16; i++) keys.insert(zobrist_castling[i]);
    for(i32 i = 0; i < 64; i++) keys.insert(zobrist_enpassant[i]);
    keys.insert(zobrist_side);
    CHECK_EQ((long long)keys.size(), 2 * 6 * 64 + 16 + 64 + 1);
}

TEST(zobrist, hash_depends_on_side_castling_and_en_passant){
    position_t a = from_fen("4k3/8/8/8/8/8/8/4K2R w K - 0 1");
    position_t b = from_fen("4k3/8/8/8/8/8/8/4K2R b K - 0 1");
    position_t c = from_fen("4k3/8/8/8/8/8/8/4K2R w - - 0 1");
    position_t d = from_fen("4k3/8/8/3pP3/8/8/8/4K2R w K d6 0 1");
    position_t e = from_fen("4k3/8/8/3pP3/8/8/8/4K2R w K - 0 1");
    CHECK(a.hash != b.hash);
    CHECK(a.hash != c.hash);
    CHECK(d.hash != e.hash);
    position_t a2 = from_fen("4k3/8/8/8/8/8/8/4K2R w K - 0 1");
    CHECK_EQ_U64(a.hash, a2.hash);
}
