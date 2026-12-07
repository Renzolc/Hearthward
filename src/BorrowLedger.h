#pragma once
// 0.37.3 crafting from storage: the pure bookkeeping (no game types), checked on the host by tests/test_borrow.cpp.
//
// When a crafting menu opens at a camp or lair, plain materials (no extra data: never stolen, never quest items) are lent
// from its storage containers to the player and every loan is written here: the item, the container it came from, how many,
// and how many of that item the player held of their own before the loan. When the menu closes, what is left of the loan
// goes back: storage is used first (the player keeps their own), so an item goes back while the player holds more than their
// own count, never more than was lent, to the container it came from. The ledger is saved in the co-save while it is open;
// a game loaded with an open ledger settles it the same way (the save holds the lent items in the player's inventory).
#include <algorithm>
#include <cstdint>
#include <functional>
#include <map>
#include <vector>

namespace BorrowLedger
{
    struct Loan
    {
        std::uint32_t item{ 0 };
        std::uint32_t source{ 0 };  // the container (reference) it came from
        std::int32_t  n{ 0 };
    };
    struct Move
    {
        std::uint32_t item{ 0 };
        std::uint32_t source{ 0 };
        std::int32_t  n{ 0 };
    };
    struct Ledger
    {
        std::vector<Loan>                         loans;
        std::map<std::uint32_t, std::int32_t>     own;   // item -> what the player held of their own before the first loan of it
        std::uint32_t                             owner{ 0 };  // the site
        bool Open() const { return !loans.empty(); }
        void Clear()
        {
            loans.clear();
            own.clear();
            owner = 0;
        }
        std::int32_t Lent(std::uint32_t a_item) const
        {
            std::int32_t n = 0;
            for (const auto& l : loans) {
                n += l.item == a_item ? l.n : 0;
            }
            return n;
        }
        // a loan of a_n of a_item from a_source; a_heldBefore: the player's count of it just before this loan (only the
        // first loan of an item records the player's own count)
        void Lend(std::uint32_t a_item, std::uint32_t a_source, std::int32_t a_n, std::int32_t a_heldBefore)
        {
            if (a_n <= 0) {
                return;
            }
            if (!own.contains(a_item)) {
                own[a_item] = std::max(0, a_heldBefore);
            }
            for (auto& l : loans) {
                if (l.item == a_item && l.source == a_source) {
                    l.n += a_n;
                    return;
                }
            }
            loans.push_back({ a_item, a_source, a_n });
        }
        // what goes back, given the player's count of each item now: per item min(lent, held - own), handed back to the
        // sources in reverse order of lending (the last container lent from is refilled first). Clears the ledger.
        std::vector<Move> Settle(const std::function<std::int32_t(std::uint32_t)>& a_held)
        {
            std::vector<Move>                     out;
            std::map<std::uint32_t, std::int32_t> back;
            for (const auto& l : loans) {
                if (!back.contains(l.item)) {
                    const std::int32_t held = std::max(0, a_held(l.item));
                    const std::int32_t ownN = own.contains(l.item) ? own[l.item] : 0;
                    back[l.item] = std::clamp(held - ownN, 0, Lent(l.item));
                }
            }
            for (auto it = loans.rbegin(); it != loans.rend(); ++it) {
                auto& left = back[it->item];
                const std::int32_t n = std::min(left, it->n);
                if (n > 0) {
                    out.push_back({ it->item, it->source, n });
                    left -= n;
                }
            }
            Clear();
            return out;
        }
        // the co-save form: [owner, nLoans, (item, source, n)*, nOwn, (item, own)*] (Arrange's HWB1 record writes these words)
        std::vector<std::uint32_t> Words() const
        {
            std::vector<std::uint32_t> w{ owner, static_cast<std::uint32_t>(loans.size()) };
            for (const auto& l : loans) {
                w.insert(w.end(), { l.item, l.source, static_cast<std::uint32_t>(l.n) });
            }
            w.push_back(static_cast<std::uint32_t>(own.size()));
            for (const auto& [i, n] : own) {
                w.insert(w.end(), { i, static_cast<std::uint32_t>(n) });
            }
            return w;
        }
        bool FromWords(const std::vector<std::uint32_t>& a_w)
        {
            Clear();
            std::size_t k = 0;
            auto        next = [&](std::uint32_t& a_v) {
                if (k >= a_w.size()) {
                    return false;
                }
                a_v = a_w[k++];
                return true;
            };
            std::uint32_t nl = 0, no = 0;
            if (!next(owner) || !next(nl) || nl > 4096) {
                Clear();
                return false;
            }
            for (std::uint32_t i = 0; i < nl; ++i) {
                Loan l;
                std::uint32_t n = 0;
                if (!next(l.item) || !next(l.source) || !next(n)) {
                    Clear();
                    return false;
                }
                l.n = static_cast<std::int32_t>(n);
                if (l.n > 0) {
                    loans.push_back(l);
                }
            }
            if (!next(no) || no > 4096) {
                Clear();
                return false;
            }
            for (std::uint32_t i = 0; i < no; ++i) {
                std::uint32_t item = 0, n = 0;
                if (!next(item) || !next(n)) {
                    Clear();
                    return false;
                }
                own[item] = static_cast<std::int32_t>(n);
            }
            return true;
        }
    };
}
