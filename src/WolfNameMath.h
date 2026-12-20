// Hearthward - summoned lairs for Skyrim Special Edition (SKSE plugin, uses CommonLibSSE-NG)
// Copyright (C) 2026 Renzo
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <string>
#include <string_view>

namespace WolfNameMath
{
    // 0.55.9: strip control chars, trim spaces, clamp to <= 32 UTF-8 bytes, and auto-capitalize the start of each word
    // (preserving any intentional mid-word capitals like "McTavish").
    inline std::string Normalize(std::string_view a_raw)
    {
        std::string n;
        n.reserve(a_raw.size());
        for (const char ch : a_raw) {
            const auto u = static_cast<unsigned char>(ch);
            if (u >= 0x20 && u != 0x7F) {
                n.push_back(ch);
            }
        }
        const auto b = n.find_first_not_of(' ');
        if (b == std::string::npos) {
            return {};
        }
        n = n.substr(b, n.find_last_not_of(' ') - b + 1);
        if (n.size() > 32) {
            n.resize(32);
            while (!n.empty() && (static_cast<unsigned char>(n.back()) & 0xC0) == 0x80) {
                n.pop_back();
            }
            if (!n.empty() && (static_cast<unsigned char>(n.back()) & 0xC0) == 0xC0) {
                n.pop_back();
            }
        }
        bool wordStart = true;
        for (char& ch : n) {
            if (ch == ' ' || ch == '-') {
                wordStart = true;
            } else {
                if (wordStart && ch >= 'a' && ch <= 'z') {
                    ch = static_cast<char>(ch - 'a' + 'A');
                }
                wordStart = false;
            }
        }
        return n;
    }
}
