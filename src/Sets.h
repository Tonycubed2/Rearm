#pragma once

// Enhanced Mode (version 7): the last weapon sets and which one a tap goes to. No game calls in here.

#include <array>
#include <cstdint>
#include <functional>
#include <vector>

namespace Sets
{
	using FormID = std::uint32_t;

	struct Hand
	{
		FormID form = 0;  // weapon, shield (ARMO), spell, or 0 for empty
		FormID enchant = 0;  // the item's own enchantment (player-enchanted), 0 if none
		float  health = 1.0f;  // tempering (ExtraHealth), 1 if none
	};

	struct Loadout
	{
		Hand   right, left;
		FormID ammo = 0;
		bool   any() const { return right.form || left.form || ammo; }
	};

	enum class Kind : std::uint32_t
	{
		kMelee = 0,
		kRanged = 1,
		kMagic = 2,
		kNone = 3
	};
	inline constexpr std::size_t kKinds = 3;
	inline constexpr std::size_t kMax = 5;

	struct Set
	{
		Loadout l;
		Kind    kind = Kind::kNone;
	};

	// the same weapons in the same hands. Tempering and ammo are left out: a sharpened sword or other arrows update the set
	inline bool SameHand(const Hand& a, const Hand& b) { return a.form == b.form && a.enchant == b.enchant; }
	inline bool Same(const Loadout& a, const Loadout& b) { return SameHand(a.right, b.right) && SameHand(a.left, b.left); }

	// b is a with its one empty hand filled: equipping a sword and then a shield is one set, not two
	inline bool Completes(const Loadout& a, const Loadout& b)
	{
		return (!a.left.form && b.left.form && a.right.form && SameHand(a.right, b.right)) ||
		       (!a.right.form && b.right.form && a.left.form && SameHand(a.left, b.left));
	}

	// newest first. The same set moves to the front. Over kMax one goes: the oldest whose weapon is no longer there
	// (a_usable, version 8), else the oldest; never the only set of its kind
	inline void Push(std::vector<Set>& a_sets, const Set& a_new, const std::function<bool(const Set&)>& a_usable = {})
	{
		if (a_new.kind == Kind::kNone) {
			return;
		}
		Set n = a_new;
		if (!a_sets.empty() && Completes(a_sets.front().l, n.l)) {
			a_sets.erase(a_sets.begin());
		}
		for (const auto& s : a_sets) {
			if (Same(s.l, n.l) && !n.l.ammo) {
				n.l.ammo = s.l.ammo;  // no arrows on right now: keep the ones it had
			}
		}
		std::erase_if(a_sets, [&](const Set& s) { return Same(s.l, n.l); });
		a_sets.insert(a_sets.begin(), n);
		while (a_sets.size() > kMax) {
			std::array<int, kKinds> count{};
			for (const auto& s : a_sets) {
				++count[static_cast<std::size_t>(s.kind)];
			}
			std::size_t victim = a_sets.size();
			for (std::size_t i = a_sets.size(); i-- > 1;) {  // never the new one
				if (count[static_cast<std::size_t>(a_sets[i].kind)] < 2) {
					continue;
				}
				if (victim == a_sets.size()) {
					victim = i;
				}
				if (a_usable && !a_usable(a_sets[i])) {
					victim = i;
					break;
				}
			}
			a_sets.erase(a_sets.begin() + static_cast<std::ptrdiff_t>(victim == a_sets.size() ? victim - 1 : victim));
		}
	}

	// version 8: are the hands what a switch wanted? A two-handed weapon fills the left hand by itself, and an emptied hand
	// may hold something that is no weapon (a torch): a_leftReadied tells
	inline bool HandsMatch(FormID a_wantRight, FormID a_wantLeft, bool a_twoHanded, FormID a_right, FormID a_left, bool a_rightReadied, bool a_leftReadied)
	{
		const bool right = a_wantRight ? a_right == a_wantRight : !a_rightReadied;
		const bool left = a_twoHanded || (a_wantLeft ? a_left == a_wantLeft : !a_leftReadied);
		return right && left;
	}

	// version 8, switching through the sets: the index a_taps taps go to from a_now (-1: none of them is in the hands), sets
	// that cannot be equipped skipped, round and round. With one other set every number of taps goes there. -1: stay
	inline int NextSet(const std::vector<bool>& a_usable, int a_now, int a_taps)
	{
		std::vector<int> others;
		const int n = static_cast<int>(a_usable.size());
		for (int i = 1; i <= n; ++i) {
			const int k = (a_now + i) % n;
			if (k != a_now && a_usable[static_cast<std::size_t>(k)]) {
				others.push_back(k);
			}
		}
		if (others.empty() || a_taps < 1) {
			return -1;
		}
		if (others.size() == 1) {
			return others[0];
		}
		const bool        here = a_now >= 0 && a_usable[static_cast<std::size_t>(a_now)];
		const std::size_t at = static_cast<std::size_t>(a_taps - 1) % (others.size() + (here ? 1 : 0));
		return at < others.size() ? others[at] : -1;
	}

	// where a_taps taps go from a_now: melee > ranged > magic > melee ..., kinds that are not available skipped.
	// Two taps skip one kind; with only one other kind they go there too. kNone: stay
	inline Kind Next(Kind a_now, const std::array<bool, kKinds>& a_available, int a_taps)
	{
		std::vector<Kind> others;
		const int start = a_now == Kind::kNone ? -1 : static_cast<int>(a_now);
		for (int i = 1; i <= static_cast<int>(kKinds); ++i) {
			const int k = (start + i) % static_cast<int>(kKinds);
			if (k != start && a_available[static_cast<std::size_t>(k)]) {
				others.push_back(static_cast<Kind>(k));
			}
		}
		if (others.empty() || a_taps < 1) {
			return Kind::kNone;
		}
		if (others.size() == 1) {
			return others[0];
		}
		const std::size_t ring = others.size() + (a_now == Kind::kNone ? 0 : 1);  // the last place is where we are now
		const std::size_t at = static_cast<std::size_t>(a_taps - 1) % ring;
		return at < others.size() ? others[at] : Kind::kNone;
	}
}
