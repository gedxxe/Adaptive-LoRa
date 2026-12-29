// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 I Gede Bagus Jayendra. Attribution terms: see NOTICE
// Runs a fuzz target over saved inputs without libFuzzer, for a compiler
// that has none (GCC, MinGW) and to reproduce a crash artifact from CI.
// Usage: replay FILE...
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <vector>

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size);

int main(int argc, char** argv) {
    for (int i = 1; i < argc; ++i) {
        FILE* file = std::fopen(argv[i], "rb");
        if (!file) {
            std::fprintf(stderr, "replay: cannot open %s\n", argv[i]);
            return 2;
        }
        std::vector<uint8_t> bytes;
        uint8_t chunk[4096];
        size_t n;
        while ((n = std::fread(chunk, 1, sizeof(chunk), file)) > 0) bytes.insert(bytes.end(), chunk, chunk + n);
        std::fclose(file);
        LLVMFuzzerTestOneInput(bytes.data(), bytes.size());
    }
    std::printf("replay: %d inputs\n", argc - 1);
    return 0;
}
