// SPDX-License-Identifier: MPL-2.0
#pragma once
#include "routing.hpp"
namespace vf::win {
// The store lists can be shared by independent packs. Remember the list
// before our append, and only rewind the header if both arrays still match.
// For an out-of-order withdrawal, copy today's list minus our own ID.
template <size_t Width> class Change {
    static_assert(Width == 8 || Width == 24);
    using Row = std::array<B, Width>;
    P header_ = 0;
    Span old_{}, after_{};
    U product_ = 0, count_ = 0;
    std::vector<Row> before_;
    static bool current(const Span& s, std::vector<Row>& out) {
        if (!s.count || s.count > 4096) return false;
        out.resize(s.count);
        return bytes(s.list, out.data(), out.size() * Width);
    }
    static bool equal(P p, const std::vector<Row>& data) noexcept {
        for (size_t i = 0; i < data.size(); i += 64) {
            std::array<Row, 64> block{};
            auto n = (std::min)(size_t{64}, data.size() - i) * Width;
            if (!bytes(p + i * Width, block.data(), n) || memcmp(block.data(), data.data() + i, n))
                return false;
        }
        return true;
    }
    bool replace(const Span& from, const Span& to) const noexcept {
        if (!sameList(header_, from) || !writable(header_, sizeof(Span)) || to.count >= from.count)
            return false;
        // The smaller count is safe with either array on the script thread.
        auto* n = reinterpret_cast<volatile LONG*>(header_ + 8);
        const auto expected = field<LONG>(&from, 8), next = field<LONG>(&to, 8);
        if (InterlockedCompareExchange(n, next, expected) != expected) return false;
        auto* list = reinterpret_cast<volatile LONG64*>(header_);
        if (InterlockedCompareExchange64(list, LONG64(to.list), LONG64(from.list)) != LONG64(from.list)) {
            InterlockedCompareExchange(n, expected, next);
            return false;
        }
        return sameList(header_, to);
    }

  public:
    bool remember(P at, U sku, U n = 1) {
        if (header_ || !at || (at & 7) || !n || !span(at, old_, 4096) || !old_.count || old_.count + n > 4096)
            return false;
        if (!current(old_, before_) || !sameList(at, old_)) return false;
        for (auto& row : before_)
            if (field<U>(row.data()) == sku) return false;
        product_ = sku;
        count_ = n;
        header_ = at;
        return true;
    }
    bool capture() noexcept {
        return header_ && span(header_, after_, 4096) && after_.count == old_.count + count_ &&
               after_.list != old_.list;
    }
    bool present() const noexcept {
        Span cur{};
        if (!header_ || !span(header_, cur, 4096)) return false;
        U count = 0;
        std::array<Row, 64> buf{};
        for (U offset = 0; offset < cur.count; offset += 64) {
            const auto n = std::min(64u, U(cur.count) - offset);
            if (!bytes(cur.list + offset * Width, buf.data(), n * Width)) return false;
            for (U i = 0; i < n; ++i)
                if (field<U>(buf[i].data()) == product_) ++count;
        }
        return count == count_ && sameList(header_, cur);
    }
    template <class Engine> bool remove(Engine& game, bool allowCopy) noexcept {
        if (!header_) return true;
        try {
            Span cur{};
            std::vector<Row> live, keep;
            if (!span(header_, cur, 4096) || !current(cur, live)) return false;
            keep.reserve(live.size());
            for (auto& r : live)
                if (field<U>(r.data()) != product_) keep.push_back(r);
            if (keep.size() == live.size()) {
                header_ = 0;
                return true;
            }
            if (keep.empty() || live.size() - keep.size() != count_) return false;
            auto next = old_;
            if (cur.list != after_.list || keep != before_ || !equal(old_.list, before_)) {
                if (!allowCopy) return false;
                const auto n = keep.size() * Width;
                void* copy = game.allocate(n);
                if (!copy || !writable(P(copy), n) || P(copy) == cur.list) return false;
                memcpy(copy, keep.data(), n);
                next = cur;
                next.list = P(copy);
                next.count = W(keep.size());
                if (next.capacity) next.capacity = next.count;
            }
            if (!equal(cur.list, live) || !replace(cur, next)) return false;
            header_ = 0;
            return true;
        } catch (...) {
            return false;
        }
    }
};
class Labels {
    U title_ = 0, detail_ = 0;
    bool templateTitle_ = false;
    static bool swap(P cell, U from, U to) noexcept {
        if (!cell || (cell & 3) || !writable(cell, sizeof(U))) return false;
        return U(InterlockedCompareExchange(reinterpret_cast<volatile LONG*>(cell), LONG(to), LONG(from))) ==
               from;
    }
    static bool cells(P manager, const Item& x, U external, Words& original, Words& copy) noexcept {
        if (!original.fetch(manager, x.base) || !copy.fetch(manager, x.sku) || !copy.distinct(original))
            return false;
        for (const U id : {x.sale.anchor, external}) {
            if (!id || id == x.base || !row(manager + 0x110, 48, id)) continue;
            Words other{};
            if (!other.fetch(manager, id) || !copy.distinct(other)) return false;
        }
        return true;
    }

  public:
    bool assign(P manager, const Item& x, U external, U title, U detail, bool keepTitle = false) noexcept {
        Words a{}, b{};
        if (!detail || !cells(manager, x, external, a, b) || detail == a.primary || detail == a.alt)
            return false;
        if (keepTitle) {
            if (title || (title_ && title_ != a.alt)) return false;
            title = a.alt;
        } else if (!title || title == detail || title == a.primary || title == a.alt)
            return false;
        if (title_ && title_ == title && detail_ == detail && b.primary == detail && b.alt == title)
            return true;
        if (b.primary != a.primary || b.alt != a.alt || !swap(b.a, a.primary, detail)) return false;
        if (!keepTitle && !swap(b.b, a.alt, title)) {
            swap(b.a, detail, a.primary);
            return false;
        }
        title_ = title;
        templateTitle_ = keepTitle;
        detail_ = detail;
        return peek<U>(b.a) == detail && peek<U>(b.b) == title && peek<U>(a.a) == a.primary &&
               peek<U>(a.b) == a.alt;
    }
    void restore(P manager, const Item& x, U external) noexcept {
        Words a{}, b{};
        if (!title_ || !cells(manager, x, external, a, b)) return;
        if (b.primary == detail_) swap(b.a, detail_, a.primary);
        if (!templateTitle_ && b.alt == title_) swap(b.b, title_, a.alt);
    }
};
} // namespace vf::win
