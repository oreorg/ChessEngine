#pragma once
#include "chess/core/position.h"
#include "chess/core/types.h"
#include <cstdint>
#include <random>

using U64 = uint64_t;

struct ZobristHash {
  U64 piece_keys[12][64];
  U64 side_key;
  U64 castling_keys[16];
  U64 ep_keys[8];

  ZobristHash() {
    std::mt19937_64 random_bitboard(1337);
    for (int piece = 0; piece < 12; piece++) {
      for (int square = 0; square < 64; square++) {
        piece_keys[piece][square] = random_bitboard();
      }
    }

    side_key = random_bitboard();

    for (int i = 0; i < 16; i++) {
      castling_keys[i] = random_bitboard();
    }

    for (int i = 0; i < 8; i++) {
      ep_keys[i] = random_bitboard();
    }
  }

  inline U64 generate_from_scratch(Position& position) {
    U64 hash = 0;
    for (int square = SQ_A1; square <= SQ_H8; square++) {
      int index = position.board[square];
      if (index == NO_PIECE_TYPE) continue;
      PieceType piece_type = static_cast<PieceType>(index);
      hash ^= piece_keys[piece_type][square];
    }

    if (position.side_to_move == BLACK) {
      hash ^= side_key;
    }

    if (position.en_passant_square != -1) {
      hash ^= ep_keys[position.en_passant_square % 8];
    }

    hash ^= castling_keys[position.castling_rights];

    return hash;
  }
};

inline ZobristHash ZOBRIST_KEYS;
