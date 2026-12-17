#pragma once
// Tag an indexed loose file whose real bytes live in a read-only SDK source.
// Loose native files have ptr==0. Archive offsets are checked separately.
constexpr u32 kSdkReadonlyLoose = 0x4c5a524f;

