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
	puts("all passed");
}
