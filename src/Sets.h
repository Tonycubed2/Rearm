#pragma once

// Enhanced Mode (version 7): the last weapon sets and which one a tap goes to. No game calls in here.

#include <algorithm>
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

	// version 10, sets the player took off the list
	inline bool SameItems(const Loadout& a, const Loadout& b) { return a.right.form == b.right.form && a.left.form == b.left.form; }

	// which set is in the hands: the one the last switch went to (a_cursor, when it is still what the hands hold), else the very
	// copies, else the same items. -1: none
	inline int InHands(const std::vector<Set>& a_sets, const Loadout& a_hands, const Loadout* a_cursor)
	{
		const auto find = [&](auto&& a_fits) {
			const auto at = std::ranges::find_if(a_sets, a_fits);
			return at == a_sets.end() ? -1 : static_cast<int>(at - a_sets.begin());
		};
		int i = a_cursor && SameItems(*a_cursor, a_hands) ? find([&](const Set& s) { return Same(s.l, *a_cursor); }) : -1;
		i = i < 0 ? find([&](const Set& s) { return Same(s.l, a_hands); }) : i;
		return i < 0 ? find([&](const Set& s) { return SameItems(s.l, a_hands); }) : i;
	}

	// a_gap: the place in the order of a set that was taken out while it was in the hands (-1: none); it is where the next tap goes on
	inline void Remove(std::vector<Set>& a_sets, int a_at, bool a_inHands, int& a_gap)
	{
		a_sets.erase(a_sets.begin() + a_at);
		if (a_inHands) {
			a_gap = a_at;
		} else if (a_gap > a_at) {
			--a_gap;
		}
	}

	// NextSet for hands that hold a set taken out at a_gap: the first tap goes to the set that came after it
	inline int NextFromGap(const std::vector<bool>& a_usable, int a_gap, int a_taps)
	{
		std::vector<int> others;
		const int n = static_cast<int>(a_usable.size());
		for (int i = 0; i < n; ++i) {
			const int k = (a_gap + i) % n;
			if (a_usable[static_cast<std::size_t>(k)]) {
				others.push_back(k);
			}
		}
		return others.empty() || a_taps < 1 ? -1 : others[static_cast<std::size_t>(a_taps - 1) % others.size()];
	}

	struct Barred
	{
		Loadout l;
		bool    chosen = false;  // the player equipped one of its items again
	};
	inline constexpr std::size_t kMaxBarred = 32;

	inline bool IsBarred(const std::vector<Barred>& a_barred, const Loadout& a_hands)
	{
		return std::ranges::any_of(a_barred, [&](const Barred& b) { return !b.chosen && SameItems(b.l, a_hands); });
	}
	inline void Bar(std::vector<Barred>& a_barred, const Loadout& a_set)
	{
		std::erase_if(a_barred, [&](const Barred& b) { return SameItems(b.l, a_set); });
		a_barred.insert(a_barred.begin(), { a_set, false });
		if (a_barred.size() > kMaxBarred) {
			a_barred.pop_back();
		}
	}
	inline void Chosen(std::vector<Barred>& a_barred, FormID a_item)
	{
		for (auto& b : a_barred) {
			b.chosen = b.chosen || (a_item && (b.l.right.form == a_item || b.l.left.form == a_item));
		}
	}
	// the hands are about to become the newest set. false: that set was taken off the list and not chosen again
	inline bool MayRecord(std::vector<Barred>& a_barred, const Loadout& a_hands)
	{
		if (IsBarred(a_barred, a_hands)) {
			return false;
		}
		std::erase_if(a_barred, [&](const Barred& b) { return SameItems(b.l, a_hands); });
		for (auto& b : a_barred) {
			b.chosen = false;  // it was for this set
		}
		return true;
	}

	// version 9: what takes the place of a weapon that broke
	enum class Type : std::uint32_t
	{
		kSword,
		kDagger,
		kAxe,
		kMace,
		kGreatsword,
		kBattleaxe,
		kWarhammer,
		kBow,
		kCrossbow,
		kOther  // staffs, fists: nothing takes their place
	};
	inline bool OneHand(Type t) { return t <= Type::kMace; }
	inline bool TwoHand(Type t) { return t >= Type::kGreatsword && t <= Type::kWarhammer; }
	inline bool Shoots(Type t) { return t == Type::kBow || t == Type::kCrossbow; }

	struct Candidate
	{
		FormID form = 0;
		Type   type = Type::kOther;
		float  damage = 0.0f;
		int    count = 0;  // carried
		bool   ammo = true;  // bow, crossbow: something to shoot is carried
	};
	enum class Pick
	{
		kNone,
		kSame,  // another copy of the very weapon
		kType,  // the same type of weapon
		kHands,  // as many hands (bow: crossbow, crossbow: bow)
		kMelee  // whatever melee weapon there is
	};

	// a_other: what the other hand keeps (0: nothing, a two-handed weapon fits). a_left: the hand to fill. a_melee: when nothing of
	// that kind is left, any melee weapon will do
	inline Pick Replace(const std::vector<Candidate>& a_bags, Type a_type, FormID a_broken, FormID a_other, bool a_left, bool a_melee, std::size_t& a_out)
	{
		const auto best = [&](auto&& a_fits) {
			std::size_t at = a_bags.size();
			for (std::size_t i = 0; i < a_bags.size(); ++i) {
				const auto& x = a_bags[i];
				// the one copy that is in the other hand stays there; a two-handed weapon needs both hands
				if (x.count < (a_other && x.form == a_other ? 2 : 1) || !x.ammo || (!OneHand(x.type) && (a_left || a_other)) || !a_fits(x)) {
					continue;
				}
				if (at == a_bags.size() || x.damage > a_bags[at].damage) {
					at = i;
				}
			}
			a_out = at;
			return at < a_bags.size();
		};
		if (a_type == Type::kOther) {
			return Pick::kNone;
		}
		if (best([&](const Candidate& x) { return x.form == a_broken; })) {
			return Pick::kSame;
		}
		if (best([&](const Candidate& x) { return x.type == a_type; })) {
			return Pick::kType;
		}
		if (best([&](const Candidate& x) {
				return OneHand(a_type) ? OneHand(x.type) : TwoHand(a_type) ? TwoHand(x.type) : Shoots(x.type);
			})) {
			return Pick::kHands;
		}
		if (a_melee && best([](const Candidate& x) { return OneHand(x.type) || TwoHand(x.type); })) {
			return Pick::kMelee;
		}
		return Pick::kNone;
	}

	// the last bow broke: the sets of that kind that cannot be used any more are forgotten. Returns how many
	inline std::size_t Forget(std::vector<Set>& a_sets, Kind a_kind, const std::function<bool(const Set&)>& a_usable)
	{
		return std::erase_if(a_sets, [&](const Set& s) { return s.kind == a_kind && !a_usable(s); });
	}

	// the set of the broken weapon becomes the set with the new one, in the same place (once, and not for another kind)
	// compared by the items alone: the broken one is no longer there to read its enchantment from
	inline bool ReplaceSet(std::vector<Set>& a_sets, const Loadout& a_was, const Set& a_new)
	{
		for (std::size_t i = 0; i < a_sets.size(); ++i) {
			if (a_sets[i].l.right.form == a_was.right.form && a_sets[i].l.left.form == a_was.left.form && a_sets[i].kind == a_new.kind) {
				a_sets[i] = a_new;
				std::size_t at = 0;
				std::erase_if(a_sets, [&](const Set& s) { return at++ != i && Same(s.l, a_new.l); });  // it had one like that already
				return true;
			}
		}
		return false;
	}

	// did a weapon break, or is a script emptying the bags? a_gone: what left the bags in that moment, a_held: what of it was in the hands
	inline bool Stripped(const std::vector<FormID>& a_gone, const std::vector<FormID>& a_held)
	{
		return a_gone.size() >= 3 || std::ranges::any_of(a_gone, [&](FormID f) { return std::ranges::find(a_held, f) == a_held.end(); });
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
