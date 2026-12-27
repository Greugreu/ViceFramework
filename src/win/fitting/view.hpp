// SPDX-License-Identifier: MPL-2.0
#pragma once
#include "../store.hpp"
#include <limits>

namespace vf::win::fitting {
namespace draw {
inline bool address(P a) noexcept {
    return sensible(a, 0x1000) && !(a & 7);
}
struct Shape {
    P model, group, extra;
};
struct Fit {
    Shape rows[3];
    Q trailing;
};
static_assert(sizeof(Fit) == 80);
struct Wardrobe {
    U count;
    P items;
    U capacity, models;
    P fits;
};
inline bool readLook(P look, Wardrobe& w) noexcept {
    if (!address(look)) return false;
    w.count = peek<U>(look + 28);
    w.items = peek<P>(look + 32);
    w.capacity = peek<U>(look + 40);
    w.models = peek<U>(look + 44);
    w.fits = peek<P>(look + 48);
    return w.count && w.count <= 64 && address(w.items);
}

inline P single(P a) noexcept {
    P list{};
    if (!address(a) || !load(a, list) || !address(list) || peek<W>(a + 8) != 1) return 0;
    const P element = peek<P>(list);
    return address(element) ? element : 0;
}
} // namespace draw
// Only the active player and that player's nearby, unique wardrobe mirror
// are eligible. The fit and trim profiles target this rig exclusively.
struct Costume {
    static constexpr U player = 0x0ab56e38u, actors = 0x0abb6918;
    static constexpr Q lucia = 0x6b13b6b43f959856ull;
    struct Position {
        float x, y, z;
        int16_t sx, sy;
    };
    static bool nearOwner(P first, P second) noexcept {
        Position p{}, q{};
        if (!load(first + 0x70, p) || !load(second + 0x70, q)) return false;
        const auto x = (p.x - q.x) + 32.f * float(p.sx - q.sx), y = (p.y - q.y) + 32.f * float(p.sy - q.sy),
                   z = p.z - q.z;
        return x * x + y * y + z * z <= 625.f;
    }
};
namespace geo {
// A retained fitting room actor must never drive the world fit.
enum class View : U { unknown, world = 0x56460101u, fitting = 0x56460102u };
inline constexpr View decodeView(U value) noexcept {
    return value == U(View::world) ? View::world : value == U(View::fitting) ? View::fitting : View::unknown;
}
struct Mirror {
    P player{}, actor{}, handler{}, look{}, slots{};
    U playerMark{}, mark{};
    bool operator==(const Mirror&) const = default;
    bool valid() const noexcept {
        return player && actor && player != actor && handler && look && slots && playerMark && mark;
    }
};
struct Presentation {
    View view{};
    Mirror last{};
    void refresh(View next) noexcept {
        if (next == View::unknown || (next == View::fitting && view != next)) last = {};
        view = next;
    }
    void observe(const Mirror& m) noexcept {
        if (view != View::fitting) return;
        last = m.valid() ? m : Mirror{};
    }
    bool retained(const Mirror& m) const noexcept { return view == View::world && last.valid() && last == m; }
};
inline thread_local Presentation presentation{};
struct Roster {
    P player{}, pool{}, slots{}, marks{}, info{}, image{};
    U size{}, count{}, mask{}, index{}, generation{};
    static constexpr U limit = 16384;
    bool init(P ped, P table, P game = 0) noexcept {
        *this = {};
        image = game;
        if (!draw::address(ped) || !draw::address(table)) return false;
        player = ped;
        pool = table;
        info = peek<P>(player + 32);
        slots = peek<P>(pool);
        marks = peek<P>(pool + 0x28);
        size = peek<U>(pool + 8);
        count = peek<U>(pool + 12);
        mask = peek<U>(pool + 0x30);
        if (!draw::address(info) || peek<Q>(info + 96) != Costume::lucia || !draw::address(slots) ||
            !draw::address(marks) || !mask || count < 1 || count > limit || size < 128 || size > 0x4000 ||
            player < slots || (player - slots) % size || (player - slots) / size >= count)
            return false;
        index = U((player - slots) / size);
        generation = peek<U>(marks + 4 * index);
        return (generation & mask) == mask;
    }
    bool stable() const noexcept {
        return generation && (generation == peek<U>(marks + 4 * index)) &&
               (!image ||
                (peek<P>(image + Costume::player) == player && peek<P>(image + Costume::actors) == pool)) &&
               peek<Q>(info + 96) == Costume::lucia && peek<P>(pool) == slots &&
               peek<P>(pool + 0x28) == marks && peek<U>(pool + 8) == size && peek<U>(pool + 12) == count &&
               peek<U>(pool + 0x30) == mask && peek<P>(player + 32) == info;
    }
    Mirror mirror(P peer, U mark) const noexcept {
        if (!player || peer == player || peer < slots || !size || (peer - slots) % size ||
            (peer - slots) / size >= count || (mark & mask) != mask || peek<P>(peer + 32) != info ||
            peek<B>(peer + 48) != 3 || !Costume::nearOwner(player, peer))
            return {};
        const P h = peek<P>(peer + 40);
        if (!draw::address(h)) return {};
        const P lk = peek<P>(h + 0x150);
        if (!draw::address(lk) || peek<U>(marks + 4 * ((peer - slots) / size)) != mark) return {};
        return {player, peer, h, lk, slots, peek<U>(marks + 4 * index), mark};
    }
};
} // namespace geo
} // namespace vf::win::fitting
