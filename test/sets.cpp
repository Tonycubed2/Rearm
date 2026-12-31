// g++ -std=c++20 -Isrc test/sets.cpp -o /tmp/sets && /tmp/sets
#include "Sets.h"
#include <cassert>
#include <cstdio>
using namespace Sets;
static Set S(Kind k, FormID r, FormID l = 0) { Set s; s.kind = k; s.l.right.form = r; s.l.left.form = l; return s; }
int main()
{
	using enum Kind;
	std::vector<Set> v;
	// Tony's session of 2026-12-31: sword/dagger, iron/mephala, battleaxe, saif, bow; then the sword breaks
	for (auto s : { S(kMelee, 1, 2), S(kMelee, 3, 4), S(kMelee, 5), S(kRanged, 6), S(kMelee, 1, 2) }) Push(v, s);
	assert(v.size() == 4 && v[0].l.right.form == 1);
	auto usable = [](const Set& s) { return s.l.right.form != 1; };
	Push(v, S(kMelee, 7), usable); Push(v, S(kMelee, 8), usable);
	assert(v.size() == 5);
	for (auto& s : v) assert(s.l.right.form != 1);  // the dead set went first
	Push(v, S(kMelee, 9)); Push(v, S(kMelee, 10)); Push(v, S(kMelee, 11)); Push(v, S(kMelee, 12));
	int bows = 0; for (auto& s : v) bows += s.kind == kRanged; assert(bows == 1 && v.size() == 5 && v[0].l.right.form == 12);
	auto none = [](const Set&) { return false; };
	Push(v, S(kMelee, 13), none); assert(v[0].l.right.form == 13 && v.size() == 5);  // never the new one
	// by type
	assert(Next(kMelee, { true, true, false }, 1) == kRanged && Next(kMelee, { true, true, false }, 2) == kRanged && Next(kMelee, { true, true, false }, 4) == kRanged);
	assert(Next(kMelee, { false, false, false }, 2) == kNone);
	assert(Next(kMelee, { true, true, true }, 2) == kMagic && Next(kMelee, { true, true, true }, 3) == kNone && Next(kMelee, { true, true, true }, 4) == kRanged);
	// through the sets
	using B = std::vector<bool>;
	B all(5, true);
	int at = 0; for (int i = 1; i <= 10; ++i) { at = NextSet(all, at, 1); assert(at == i % 5); }  // round and round, nothing left out
	assert(NextSet(all, 1, 2) == 3 && NextSet(all, 4, 2) == 1 && NextSet(all, 0, 5) == -1 && NextSet(all, -1, 1) == 0 && NextSet(all, -1, 5) == 4);
	assert(NextSet(B{ true, false, true }, 0, 1) == 2 && NextSet(B{ true, false, true }, 0, 2) == 2);  // one other: any taps
	assert(NextSet(B{ false, true, true }, 0, 1) == 1 && NextSet(B{ false, true, true }, 0, 2) == 2 && NextSet(B{ false, true, true }, 0, 3) == 1);  // the one in the hands broke
	assert(NextSet(B{ true }, 0, 1) == -1 && NextSet(B{ true }, -1, 1) == 0 && NextSet(B{}, -1, 1) == -1 && NextSet(B{ true, false }, 0, 1) == -1);
	// hands
	assert(HandsMatch(1, 2, false, 1, 2, true, true) && !HandsMatch(1, 2, false, 2, 0, true, false));
	assert(HandsMatch(6, 0, true, 6, 6, true, true) && HandsMatch(1, 0, false, 1, 99, true, false) && !HandsMatch(1, 0, false, 1, 2, true, true));
	for (unsigned x = 1, i = 0; i < 200000; ++i) {
		x = x * 1103515245u + 12345u; const int n = (x >> 16) % 6; B u; for (int k = 0; k < n; ++k) u.push_back((x >> (k + 8)) & 1);
		const int now = n ? int((x >> 4) % (n + 1)) - 1 : -1; const int t = NextSet(u, now, 1 + (x >> 20) % 6);
		assert(t == -1 || (t != now && u[t]));
	}
	// version 9: what takes the place of a broken weapon
	{
		using T = Type; std::size_t at = 0;
		const std::vector<Candidate> bags{ { 10, T::kSword, 12, 1 }, { 11, T::kSword, 20, 1 }, { 12, T::kMace, 30, 1 }, { 13, T::kDagger, 40, 1 }, { 14, T::kGreatsword, 50, 1 },
			{ 15, T::kWarhammer, 60, 1 }, { 16, T::kBow, 19, 1 }, { 17, T::kCrossbow, 25, 1 }, { 18, T::kAxe, 15, 2 } };
		const auto go = [&](const std::vector<Candidate>& b, T type, FormID broken, FormID other = 0, bool left = false, bool melee = true) {
			const auto pick = Replace(b, type, broken, other, left, melee, at); return std::pair{ pick, pick == Pick::kNone ? 0u : b[at].form };
		};
		const auto without = [&](std::initializer_list<FormID> l) { auto b = bags; std::erase_if(b, [&](auto& c) { return std::find(l.begin(), l.end(), c.form) != l.end(); }); return b; };
		// each type finds the best of its own
		assert(go(bags, T::kSword, 1) == std::pair(Pick::kType, 11u) && go(bags, T::kMace, 1) == std::pair(Pick::kType, 12u) && go(bags, T::kDagger, 1) == std::pair(Pick::kType, 13u));
		assert(go(bags, T::kAxe, 1) == std::pair(Pick::kType, 18u) && go(bags, T::kGreatsword, 1) == std::pair(Pick::kType, 14u) && go(bags, T::kWarhammer, 1) == std::pair(Pick::kType, 15u));
		assert(go(bags, T::kBow, 1) == std::pair(Pick::kType, 16u) && go(bags, T::kCrossbow, 1) == std::pair(Pick::kType, 17u));
		// none of the type: as many hands. A battleaxe is no warhammer, but both need two hands
		assert(go(bags, T::kBattleaxe, 1) == std::pair(Pick::kHands, 15u) && go(without({ 12 }), T::kMace, 1) == std::pair(Pick::kHands, 13u));
		// the same weapon again, even when another sword is better
		assert(go(bags, T::kSword, 10) == std::pair(Pick::kSame, 10u));
		// the one copy in the other hand stays there, of two one is free
		assert(go(bags, T::kSword, 1, 11, true) == std::pair(Pick::kType, 10u) && go(bags, T::kAxe, 1, 18) == std::pair(Pick::kType, 18u));
		assert(go(without({ 10 }), T::kSword, 1, 11, true) == std::pair(Pick::kHands, 13u));
		// nothing two-handed beside another item or in the left hand
		assert(go({ bags[4] }, T::kSword, 1, 99).first == Pick::kNone && go({ bags[4] }, T::kSword, 1, 0, true).first == Pick::kNone && go({ bags[4] }, T::kSword, 1) == std::pair(Pick::kMelee, 14u));
		assert(go({ bags[4] }, T::kSword, 1, 0, false, false).first == Pick::kNone && go({}, T::kSword, 1).first == Pick::kNone && go(bags, T::kOther, 1).first == Pick::kNone);
		// bows: the crossbow, only with something to shoot, and never a sword
		assert(go(without({ 16 }), T::kBow, 1, 0, false, false) == std::pair(Pick::kHands, 17u) && go(without({ 16, 17 }), T::kBow, 1, 0, false, false).first == Pick::kNone);
		auto dry = bags; dry[6].ammo = false; assert(go(dry, T::kBow, 1, 0, false, false) == std::pair(Pick::kHands, 17u)); dry[7].ammo = false; assert(go(dry, T::kBow, 1, 0, false, false).first == Pick::kNone);
		// the sets: the new weapon in the place of the broken one, no doubles
		std::vector<Set> w{ S(kMelee, 1), S(kRanged, 6), S(kMelee, 2, 3) };
		assert(ReplaceSet(w, S(kMelee, 2, 3).l, S(kMelee, 4, 3)) && w.size() == 3 && w[2].l.right.form == 4 && w[2].l.left.form == 3);
		assert(ReplaceSet(w, S(kMelee, 4, 3).l, S(kMelee, 1)) && w.size() == 2 && w[0].kind == kRanged && w[1].l.right.form == 1);
		assert(!ReplaceSet(w, S(kMelee, 77).l, S(kMelee, 5)) && w.size() == 2);
		// the last bow: its sets go, the others and a bow that is still there stay. A new bow is a set again
		std::vector<Set> f{ S(kRanged, 6), S(kMelee, 1), S(kRanged, 7), S(kMagic, 8) };
		assert(Forget(f, kRanged, [](const Set& x) { return x.l.right.form == 7; }) == 1 && f.size() == 3);
		assert(Forget(f, kRanged, [](const Set&) { return false; }) == 1 && f.size() == 2 && f[0].kind == kMelee && f[1].kind == kMagic);
		Push(f, S(kRanged, 9)); assert(f.size() == 3 && f[0].l.right.form == 9);
		// broken or taken by a script
		assert(!Stripped({ 1 }, { 1 }) && !Stripped({ 1, 2 }, { 1, 2 }) && Stripped({ 1, 5 }, { 1 }) && Stripped({ 1, 2, 3 }, { 1, 2, 3 }) && Stripped({ 1, 5, 6, 7 }, { 1 }));
	}
	puts("all passed");
}
