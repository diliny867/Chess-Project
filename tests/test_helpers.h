#pragma once

#include "test_framework.h"

#include "chess.h"
#include "engine.h"
#include "notations.h"


static void test_put_piece(position_t* pos, bool black, piece_t piece, i32 index){
    put_piece(pos, black, piece, index);
}
static position_t from_fen(const char* fen){
    return parse_fen((char*)fen, test_put_piece);
}
static position_t start_pos(){
    return from_fen("rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1");
}
static void test_do_move(position_t* pos, move_t move){
    do_move(pos, move);
}

// "e4" -> 28
static i32 sq(const char* name){
    return (name[1] - '1') * 8 + (name[0] - 'a');
}
static u64 bb(const char* name){
    return 1ull << sq(name);
}

static piece_t piece_from_letter(char c){
    switch(c){
    case 'n': return KNIGHT;
    case 'b': return BISHOP;
    case 'r': return ROOK;
    case 'q': return QUEEN;
    case 'k': return KING;
    default:  return PAWN;
    }
}


static i32 legal_count(position_t* pos){
    move_t moves[MAX_MOVES];
    return get_moves(pos, moves, true);
}
static i32 pseudo_count(position_t* pos){
    move_t moves[MAX_MOVES];
    return get_moves(pos, moves, false);
}
static i32 count_type(position_t* pos, move_type_e type){
    move_t moves[MAX_MOVES];
    i32 n = get_moves(pos, moves, true), count = 0;
    for(i32 i = 0; i < n; i++) if(move_get_type(moves[i]) == type) count++;
    return count;
}
static i32 count_piece_moves(position_t* pos, piece_t piece){
    move_t moves[MAX_MOVES];
    i32 n = get_moves(pos, moves, true), count = 0;
    for(i32 i = 0; i < n; i++) if((piece_t)move_get_piece(moves[i]) == piece) count++;
    return count;
}

// finds a legal move by coordinates, promotions need the fifth letter: "e7e8q"
static bool find_move(position_t* pos, const char* uci, move_t* out){
    move_t moves[MAX_MOVES];
    i32 n = get_moves(pos, moves, true);
    i32 from = sq(uci), to = sq(uci + 2);
    piece_t promo = uci[4] ? piece_from_letter(uci[4]) : EMPTY_PIECE;
    for(i32 i = 0; i < n; i++){
        if((i32)move_get_from(moves[i]) != from || (i32)move_get_to(moves[i]) != to) continue;
        if(move_get_type(moves[i]) == PROMOTION && (promo == EMPTY_PIECE || (piece_t)move_get_spec1(moves[i]) != promo)) continue;
        *out = moves[i];
        return true;
    }
    return false;
}
static bool has_move(position_t* pos, const char* uci){
    move_t move;
    return find_move(pos, uci, &move);
}
static move_t get_move(position_t* pos, const char* uci){
    move_t move = 0;
    bool found = find_move(pos, uci, &move);
    CHECK(found);
    return move;
}
// plays a legal move, returns false if it is not legal
static bool play(position_t* pos, const char* uci){
    move_t move;
    if(!find_move(pos, uci, &move)) return false;
    do_move(pos, move);
    return true;
}
// plays "e2e4 e7e5 ..."
static void play_all(position_t* pos, const char* moves){
    std::string s = moves;
    size_t at = 0;
    while(at < s.size()){
        size_t end = s.find(' ', at);
        if(end == std::string::npos) end = s.size();
        std::string m = s.substr(at, end - at);
        if(!m.empty()){
            bool ok = play(pos, m.c_str());
            CHECK(ok);
            if(!ok) printf("    could not play %s\n", m.c_str());
        }
        at = end + 1;
    }
}

static std::string fen_of(position_t* pos){
    return std::string(position_to_fen(pos));
}
// placement, side, castling and en passant only, without the clocks
static std::string fen_state_of(position_t* pos){
    std::string fen = fen_of(pos);
    size_t at = 0;
    for(i32 i = 0; i < 4; i++) at = fen.find(' ', at) + 1;
    return fen.substr(0, at - 1);
}
static std::string pgn_of(position_t* pos, move_t move){
    char buf[32] = { 0 };
    write_move_pgn(buf, pos, move);
    return std::string(buf);
}
static std::string pgn_of(position_t* pos, const char* uci){
    return pgn_of(pos, get_move(pos, uci));
}

// structural checks

// bitboards, square table, king count and incremental hash all agree
static bool position_is_consistent(position_t* pos){
    u64 white = pos->colors[CWHITE], black = pos->colors[CBLACK];
    if(white & black) return false;
    if(pos->all_pieces != (white | black)) return false;

    u64 seen = 0;
    for(piece_t p = PIECE_FROM; p < PIECE_MAX; p++){
        if(pos->pieces[p] & seen) return false;
        seen |= pos->pieces[p];
    }
    if(seen != pos->all_pieces) return false;

    for(i32 i = 0; i < 64; i++){
        u64 bit = 1ull << i;
        piece_t expected = EMPTY_PIECE;
        for(piece_t p = PIECE_FROM; p < PIECE_MAX; p++) if(pos->pieces[p] & bit) expected = p;
        if(pos->pieces_in_squares[i] != expected) return false;
    }
    if(bit_count(pos->pieces[KING] & white) != 1) return false;
    if(bit_count(pos->pieces[KING] & black) != 1) return false;
    if(pos->hash != calculate_hash(pos)) return false;
    return true;
}

// all derived data matches a position rebuilt from its fen
static bool derived_state_matches_rebuild(position_t* pos){
    ensure_setup(pos);
    position_t rebuilt = from_fen(position_to_fen(pos));
    bool turn = pos->blacks_turn;
    if(rebuilt.blacks_turn != turn) return false;
    for(piece_t p = PIECE_FROM; p < PIECE_MAX; p++){
        if(pos->pseudo_attacks[p] != rebuilt.pseudo_attacks[p]) return false;
    }
    if(pos->all_pseudo_attacks != rebuilt.all_pseudo_attacks) return false;
    if(pos->pinneds[turn]      != rebuilt.pinneds[turn])      return false;
    if(pos->pinned_masks[turn] != rebuilt.pinned_masks[turn]) return false;
    if(pos->checkers   != rebuilt.checkers)   return false;
    if(pos->check_mask != rebuilt.check_mask) return false;
    if(pos->hash       != rebuilt.hash)       return false;
    if(legal_count(pos) != legal_count(&rebuilt)) return false;
    return true;
}

// fen mirroring (colors swapped, board flipped), evaluation must be symmetric

static std::string mirror_fen(const char* fen){
    std::vector<std::string> fields;
    std::string cur;
    for(const char* c = fen; ; c++){
        if(*c == ' ' || *c == '\0'){ fields.push_back(cur); cur.clear(); if(*c == '\0') break; }
        else cur += *c;
    }
    auto swap_case = [](char c){ return (char)(isupper((unsigned char)c) ? tolower(c) : toupper(c)); };

    std::vector<std::string> ranks;
    std::string rank;
    for(char c : fields[0]){
        if(c == '/'){ ranks.push_back(rank); rank.clear(); }
        else rank += swap_case(c);
    }
    ranks.push_back(rank);
    std::string board;
    for(i32 i = (i32)ranks.size() - 1; i >= 0; i--){
        board += ranks[i];
        if(i > 0) board += '/';
    }

    std::string side = fields[1] == "w" ? "b" : "w";

    std::string castling;
    for(char order : std::string("KQkq")){
        char original = swap_case(order);
        if(fields[2].find(original) != std::string::npos) castling += order;
    }
    if(castling.empty()) castling = "-";

    std::string ep = fields[3];
    if(ep != "-") ep[1] = (char)('1' + ('8' - ep[1]));

    return board + " " + side + " " + castling + " " + ep + " " + fields[4] + " " + fields[5];
}

static u64 test_random(u64* state){
    return splitmix64(state);
}
