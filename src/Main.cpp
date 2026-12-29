// Rearm - hold the Ready Weapon key (R) to get your weapons back.
//
// Every time you equip a weapon, shield, ammo or a spell in a hand, Rearm remembers that loadout (kept in the save, in
// the SKSE co-save). When you lose it - disarmed, knocked down, a mod unequipped it - hold the Ready Weapon key for 4
// seconds (Rearm.ini: fHoldSeconds): the remembered loadout is equipped again and drawn. A tap of the key still draws
// and sheathes as always; only a long hold rearms.
//  - The very item when you have it (the copy with the same enchantment and tempering first).
//  - A disarmed weapon lying on the ground near you (within 25 m, yours or nobody's) is picked up first.
//  - Gone (dropped far away, sold, broken by a mod): the most powerful item of the same kind you carry instead: a weapon
//    of the same type (sword, greatsword, bow, ...) with the highest damage, your best shield, the strongest arrows or
//    bolts. A spell you still know is equipped again.
//
// Version 2: nothing remembered yet (a save where the hands were already empty when it was loaded, so there was nothing
// to remember) no longer just says "no weapons remembered yet": the most powerful weapon you carry (highest damage, any
// type) is equipped and drawn, with your best shield in the left hand when that weapon is one-handed.
//
// Version 3: hold R for 3 seconds (was 4) and Rearm looks where you look (the camera at the centre of the screen):
//  - looking up (at the ceiling, 30 degrees or more above level): your best bow and your best arrows - never Mephala's
//    arrows or "Last Chance" arrows;
//  - looking level or down: your two best one-handed weapons, one in each hand; with only one, that one.
//  - nothing of that kind in your bags: the remembered loadout as before (and the best weapon you carry).
// A disarmed weapon lying near you is still picked up first.
//
// Version 4: no waiting when your hands are empty. When you press R and nothing is in your hands (no weapon, shield,
// spell or scroll - bare fists or a torch only count as empty), Rearm equips at once on the key press:
//  - your remembered weapons when you still carry one of them (or it lies near you), else
//  - the choice by where you look (up: best bow and arrows; level or down: two best one-handed weapons).
// The game's own R then draws them; if it sheathed instead (your fists were out), Rearm draws them again.
// With something already in your hands, R draws and sheathes as always and a 3 second hold still rearms by where you look.
// Not in menus, dialogue, while the game is paused, while fighting controls are disabled, or in an OStim scene.
//
// Version 5: look up and press R - your best bow and best arrows at once, whatever is in your hands (sword, spells,
// shield, empty hands), and the bow is drawn, so flying enemies can be shot right away. "Up" is the view at the centre
// of the screen (the game's world camera, first and third person) at least fLookUpDegrees (Rearm.ini, default 25) above
// level; the 3 second hold uses the same angle. A bow or crossbow already in your hand: R draws and sheathes as always,
// nothing is swapped. Looking level or down: as in version 4.
// The game acts on the Ready Weapon press itself (ReadyWeaponHandler::ProcessButton, 1.6.1170 at +0x79F5F0: only when
// value != 0 and heldDownSecs == 0; it calls DrawWeaponMagicHands(weapon state < kDrawn)), so on that same press it
// sheathes whatever was drawn. Rearm then watches the weapon state for up to 3 seconds and draws the bow as soon as the
// sheathe has finished, until the bow is out.
#include "PCH.h"

#include <SimpleIni.h>

#undef GetObject  // windows.h maps it to GetObjectW

SKSEPluginInfo(
	.Version = REL::Version{ 5, 0, 0, 0 },
	.Name = "Rearm"sv,
	.Author = "tonycubed2"sv,
	.StructCompatibility = SKSE::StructCompatibility::Independent,
	.RuntimeCompatibility = SKSE::VersionIndependence::AddressLibrary)

namespace
{
	// ---------------------------------------------------------------- settings (Data\SKSE\Plugins\Rearm.ini)
	struct Settings
	{
		float holdSeconds = 3.0f;
		float pickUpRange = 1750.0f;  // game units (25 m); 0 = never pick up
		bool  notify = true;
		bool  drawAfter = true;
		float lookUpDegrees = 25.0f;  // at least this far above level counts as looking up
	} g_set;

	void LoadSettings()
	{
		CSimpleIniA ini;
		ini.SetUnicode();
		if (ini.LoadFile(L"Data\\SKSE\\Plugins\\Rearm.ini") < 0) {
			logger::info("Rearm.ini not found: defaults (hold {} s)", g_set.holdSeconds);
			return;
		}
		g_set.holdSeconds = std::clamp(static_cast<float>(ini.GetDoubleValue("General", "fHoldSeconds", 3.0)), 0.5f, 30.0f);
		g_set.pickUpRange = std::clamp(static_cast<float>(ini.GetDoubleValue("General", "fPickUpRange", 1750.0)), 0.0f, 10000.0f);
		g_set.notify = ini.GetBoolValue("General", "bNotify", true);
		g_set.drawAfter = ini.GetBoolValue("General", "bDrawAfter", true);
		g_set.lookUpDegrees = std::clamp(static_cast<float>(ini.GetDoubleValue("General", "fLookUpDegrees", 25.0)), 5.0f, 85.0f);
		logger::info("settings: hold {} s, pick-up range {}, notifications {}, draw after {}, looking up from {} degrees", g_set.holdSeconds,
			g_set.pickUpRange, g_set.notify, g_set.drawAfter, g_set.lookUpDegrees);
	}

	// ---------------------------------------------------------------- the remembered loadout
	struct Hand
	{
		RE::FormID      form = 0;  // weapon, shield (ARMO), spell, or 0 for empty
		RE::FormID      enchant = 0;  // the item's own enchantment (player-enchanted), 0 if none
		float           health = 1.0f;  // tempering (ExtraHealth), 1 if none
	};
	struct Loadout
	{
		Hand       right, left;
		RE::FormID ammo = 0;
		bool       any() const { return right.form || left.form || ammo; }
	};

	std::mutex                            g_lock;
	Loadout                               g_loadout;
	std::chrono::steady_clock::time_point g_quietUntil{};  // our own equips are not remembered as the player's choice
	bool                                  g_snapshotQueued = false;

	std::string NameOf(const RE::TESForm* f)
	{
		if (!f) {
			return "nothing";
		}
		const char* n = f->GetName();
		return n && *n ? n : std::format("{:08X}", f->GetFormID());
	}

	Hand ReadHand(RE::PlayerCharacter* p, bool a_left)
	{
		Hand h;
		auto* form = p->GetEquippedObject(a_left);
		if (!form) {
			return h;
		}
		h.form = form->GetFormID();
		if (auto* entry = a_left ? p->GetEquippedEntryData(true) : p->GetEquippedEntryData(false)) {
			if (entry->extraLists) {
				for (auto* xl : *entry->extraLists) {
					if (!xl || !(xl->HasType(RE::ExtraDataType::kWorn) || xl->HasType(RE::ExtraDataType::kWornLeft))) {
						continue;
					}
					if (auto* e = xl->GetByType<RE::ExtraEnchantment>(); e && e->enchantment) {
						h.enchant = e->enchantment->GetFormID();
					}
					if (auto* hp = xl->GetByType<RE::ExtraHealth>()) {
						h.health = hp->health;
					}
					break;
				}
			}
		}
		return h;
	}

	void Snapshot()
	{
		auto* p = RE::PlayerCharacter::GetSingleton();
		if (!p) {
			return;
		}
		Loadout l;
		l.right = ReadHand(p, false);
		l.left = ReadHand(p, true);
		if (auto* a = p->GetCurrentAmmo()) {
			l.ammo = a->GetFormID();
		}
		if (!l.right.form && !l.left.form) {
			return;  // empty hands (disarmed, or sheathed by unequipping): keep what was there
		}
		std::scoped_lock lk(g_lock);
		if (l.ammo == 0) {
			l.ammo = g_loadout.ammo;  // a bow drawn later finds the last arrows again
		}
		const bool changed = l.right.form != g_loadout.right.form || l.left.form != g_loadout.left.form || l.ammo != g_loadout.ammo;
		g_loadout = l;
		if (changed) {
			logger::info("remembered: right {}, left {}, ammo {}", NameOf(RE::TESForm::LookupByID(l.right.form)),
				NameOf(RE::TESForm::LookupByID(l.left.form)), NameOf(RE::TESForm::LookupByID(l.ammo)));
		}
	}

	void QueueSnapshot()
	{
		{
			std::scoped_lock lk(g_lock);
			if (g_snapshotQueued) {
				return;
			}
			g_snapshotQueued = true;
		}
		// the equipped state settles after the event: read it a moment later on the main thread
		std::thread([] {
			std::this_thread::sleep_for(std::chrono::milliseconds(300));
			SKSE::GetTaskInterface()->AddTask([] {
				{
					std::scoped_lock lk(g_lock);
					g_snapshotQueued = false;
					if (std::chrono::steady_clock::now() < g_quietUntil) {
						return;
					}
				}
				Snapshot();
			});
		}).detach();
	}

	// ---------------------------------------------------------------- finding the items
	RE::InventoryEntryData* Entry(RE::TESObjectREFR::InventoryItemMap& a_inv, RE::TESBoundObject* a_obj, std::int32_t* a_count = nullptr)
	{
		if (auto it = a_inv.find(a_obj); it != a_inv.end() && it->second.first > 0) {
			if (a_count) {
				*a_count = it->second.first;
			}
			return it->second.second.get();
		}
		return nullptr;
	}

	// the extra data list of the copy that matches the remembered one best (same enchantment, then same tempering)
	RE::ExtraDataList* BestCopy(RE::InventoryEntryData* a_entry, const Hand& a_hand)
	{
		if (!a_entry || !a_entry->extraLists) {
			return nullptr;
		}
		RE::ExtraDataList* best = nullptr;
		int                bestScore = -1;
		for (auto* xl : *a_entry->extraLists) {
			if (!xl) {
				continue;
			}
			int score = 0;
			auto* e = xl->GetByType<RE::ExtraEnchantment>();
			if ((e && e->enchantment ? e->enchantment->GetFormID() : 0) == a_hand.enchant) {
				score += 2;
			}
			auto* hp = xl->GetByType<RE::ExtraHealth>();
			if (std::abs((hp ? hp->health : 1.0f) - a_hand.health) < 0.001f) {
				score += 1;
			}
			if (score > bestScore) {
				bestScore = score;
				best = xl;
			}
		}
		return best;
	}

	bool IsShield(const RE::TESForm* f)
	{
		auto* a = f ? f->As<RE::TESObjectARMO>() : nullptr;
		return a && a->IsShield();
	}

	// the most powerful item of the same kind in the inventory
	RE::TESBoundObject* Replacement(RE::TESObjectREFR::InventoryItemMap& a_inv, const RE::TESForm* a_lost, RE::TESBoundObject* a_notThis = nullptr)
	{
		RE::TESBoundObject* best = nullptr;
		float               bestValue = -1.0f;
		if (auto* w = a_lost ? a_lost->As<RE::TESObjectWEAP>() : nullptr) {
			const auto type = w->GetWeaponType();
			for (auto& [obj, data] : a_inv) {
				auto* cand = obj ? obj->As<RE::TESObjectWEAP>() : nullptr;
				if (!cand || data.first <= 0 || cand == a_notThis || cand->GetWeaponType() != type || !cand->GetPlayable()) {
					continue;
				}
				const float v = static_cast<float>(cand->GetAttackDamage());
				if (v > bestValue) {
					bestValue = v;
					best = cand;
				}
			}
		} else if (IsShield(a_lost)) {
			for (auto& [obj, data] : a_inv) {
				auto* cand = obj ? obj->As<RE::TESObjectARMO>() : nullptr;
				if (!cand || data.first <= 0 || cand == a_notThis || !cand->IsShield() || !cand->GetPlayable()) {
					continue;
				}
				const float v = cand->GetArmorRating();
				if (v > bestValue) {
					bestValue = v;
					best = cand;
				}
			}
		} else if (auto* am = a_lost ? a_lost->As<RE::TESAmmo>() : nullptr) {
			const bool bolt = const_cast<RE::TESAmmo*>(am)->IsBolt();
			for (auto& [obj, data] : a_inv) {
				auto* cand = obj ? obj->As<RE::TESAmmo>() : nullptr;
				if (!cand || data.first <= 0 || !cand->GetPlayable()) {
					continue;
				}
				if (bolt != cand->IsBolt()) {
					continue;
				}
				const float v = static_cast<float>(cand->GetRuntimeData().data.damage);
				if (v > bestValue) {
					bestValue = v;
					best = cand;
				}
			}
		}
		return best;
	}

	// a disarmed item lying near the player: picked up
	bool PickUpNearby(RE::PlayerCharacter* p, RE::TESBoundObject* a_obj)
	{
		if (!a_obj || g_set.pickUpRange <= 0.0f) {
			return false;
		}
		RE::TESObjectREFR* found = nullptr;
		float              bestDist = g_set.pickUpRange;
		if (auto* tes = RE::TES::GetSingleton()) {
			tes->ForEachReferenceInRange(p, g_set.pickUpRange, [&](RE::TESObjectREFR* r) {
				if (!r || r->GetBaseObject() != a_obj || r->IsDisabled() || r->IsDeleted() || r->IsMarkedForDeletion()) {
					return RE::BSContainer::ForEachResult::kContinue;
				}
				auto* owner = r->GetOwner();
				if (owner && owner != p->GetActorBase() && owner != p) {
					return RE::BSContainer::ForEachResult::kContinue;  // someone else's: no stealing
				}
				const float d = r->GetPosition().GetDistance(p->GetPosition());
				if (d < bestDist) {
					bestDist = d;
					found = r;
				}
				return RE::BSContainer::ForEachResult::kContinue;
			});
		}
		if (!found) {
			return false;
		}
		logger::info("picked up {} from the ground ({:.0f} away)", NameOf(a_obj), bestDist);
		p->PickUpObject(found, 1, false, false);
		return true;
	}

	// ---------------------------------------------------------------- rearming
	void RearmRemembered(bool a_draw = true)
	{
		auto* p = RE::PlayerCharacter::GetSingleton();
		auto* em = RE::ActorEquipManager::GetSingleton();
		auto* dom = RE::BGSDefaultObjectManager::GetSingleton();
		if (!p || !em || !dom || p->IsDead()) {
			return;
		}
		Loadout l;
		{
			std::scoped_lock lk(g_lock);
			l = g_loadout;
			g_quietUntil = std::chrono::steady_clock::now() + std::chrono::seconds(2);
		}
		if (!l.any()) {
			// nothing remembered: the most powerful weapon carried, and the best shield with a one-handed one
			auto                 inv0 = p->GetInventory();
			RE::TESObjectWEAP*   best = nullptr;
			for (auto& [obj, data] : inv0) {
				auto* w = obj ? obj->As<RE::TESObjectWEAP>() : nullptr;
				if (!w || data.first <= 0 || !w->GetPlayable() || w->IsStaff() || w->GetWeaponType() == RE::WEAPON_TYPE::kHandToHandMelee) {
					continue;
				}
				if (!best || w->GetAttackDamage() > best->GetAttackDamage()) {
					best = w;
				}
			}
			if (!best) {
				logger::info("nothing remembered and no weapon carried");
				if (g_set.notify) {
					RE::SendHUDMessage::ShowHUDMessage("Rearm: you carry no weapon", nullptr, false);
				}
				return;
			}
			auto* rs = dom->GetObject<RE::BGSEquipSlot>(RE::DEFAULT_OBJECT::kRightHandEquip);
			auto* ls = dom->GetObject<RE::BGSEquipSlot>(RE::DEFAULT_OBJECT::kLeftHandEquip);
			em->EquipObject(p, best, nullptr, 1, rs, false, false, true, true);
			std::string msg = "Rearm: nothing remembered - equipped your best weapon, " + NameOf(best);
			const auto  t = best->GetWeaponType();
			const bool  oneHanded = t == RE::WEAPON_TYPE::kOneHandSword || t == RE::WEAPON_TYPE::kOneHandDagger ||
			                       t == RE::WEAPON_TYPE::kOneHandAxe || t == RE::WEAPON_TYPE::kOneHandMace;
			if (oneHanded) {
				RE::TESObjectARMO* shield = nullptr;
				for (auto& [obj, data] : inv0) {
					auto* a = obj ? obj->As<RE::TESObjectARMO>() : nullptr;
					if (a && data.first > 0 && a->IsShield() && a->GetPlayable() && (!shield || a->GetArmorRating() > shield->GetArmorRating())) {
						shield = a;
					}
				}
				if (shield) {
					em->EquipObject(p, shield, nullptr, 1, ls, false, false, true, true);
					msg += " and " + NameOf(shield);
				}
			}
			if (best->IsBow() || best->IsCrossbow()) {
				RE::TESAmmo* arrows = nullptr;
				const bool   bolts = best->IsCrossbow();
				for (auto& [obj, data] : inv0) {
					auto* am = obj ? obj->As<RE::TESAmmo>() : nullptr;
					if (am && data.first > 0 && am->GetPlayable() && am->IsBolt() == bolts &&
						(!arrows || am->GetRuntimeData().data.damage > arrows->GetRuntimeData().data.damage)) {
						arrows = am;
					}
				}
				if (arrows) {
					em->EquipObject(p, arrows, nullptr, 1, nullptr, false, false, false, true);
				}
			}
			if (a_draw && g_set.drawAfter) {
				p->DrawWeaponMagicHands(true);
			}
			logger::info("{}", msg);
			if (g_set.notify) {
				RE::SendHUDMessage::ShowHUDMessage(msg.c_str(), nullptr, false);
			}
			return;
		}
		auto* rightSlot = dom->GetObject<RE::BGSEquipSlot>(RE::DEFAULT_OBJECT::kRightHandEquip);
		auto* leftSlot = dom->GetObject<RE::BGSEquipSlot>(RE::DEFAULT_OBJECT::kLeftHandEquip);
		std::vector<std::string> done, replaced, missing;

		// disarmed items on the ground first
		for (const auto id : { l.right.form, l.left.form }) {
			auto* obj = RE::TESForm::LookupByID<RE::TESBoundObject>(id);
			if (obj && !obj->As<RE::SpellItem>()) {
				auto inv = p->GetInventory();
				if (!Entry(inv, obj)) {
					PickUpNearby(p, obj);
				}
			}
		}

		auto inv = p->GetInventory();
		RE::TESBoundObject* rightUsed = nullptr;
		auto equipHand = [&](const Hand& h, bool a_left) {
			if (!h.form) {
				return;
			}
			auto* form = RE::TESForm::LookupByID(h.form);
			if (!form) {
				return;
			}
			auto* slot = a_left ? leftSlot : rightSlot;
			if (auto* spell = form->As<RE::SpellItem>()) {
				if (p->HasSpell(spell)) {
					if (p->GetEquippedObject(a_left) != spell) {
						em->EquipSpell(p, spell, slot);
					}
					done.push_back(NameOf(spell));
				} else {
					missing.push_back(NameOf(spell));
				}
				return;
			}
			auto* obj = form->As<RE::TESBoundObject>();
			if (!obj) {
				return;
			}
			if (p->GetEquippedObject(a_left) == form) {
				done.push_back(NameOf(form));
				if (!a_left) {
					rightUsed = obj;
				}
				return;
			}
			std::int32_t count = 0;
			auto*        entry = Entry(inv, obj, &count);
			// the same weapon in both hands needs two of them
			if (entry && a_left && rightUsed == obj && count < 2) {
				entry = nullptr;
			}
			if (entry) {
				em->EquipObject(p, obj, BestCopy(entry, h), 1, IsShield(obj) ? nullptr : slot, false, false, true, true);
				done.push_back(NameOf(obj));
				if (!a_left) {
					rightUsed = obj;
				}
				return;
			}
			auto* rep = Replacement(inv, form);
			if (rep && a_left && rep == rightUsed) {
				std::int32_t c = 0;
				Entry(inv, rep, &c);
				if (c < 2) {
					rep = Replacement(inv, form, rep);
				}
			}
			if (rep) {
				auto* e = Entry(inv, rep);
				em->EquipObject(p, rep, e && e->extraLists && !e->extraLists->empty() ? e->extraLists->front() : nullptr, 1,
					IsShield(rep) ? nullptr : slot, false, false, true, true);
				replaced.push_back(NameOf(form) + " -> " + NameOf(rep));
				if (!a_left) {
					rightUsed = rep;
				}
			} else {
				missing.push_back(NameOf(form));
			}
		};
		equipHand(l.right, false);
		// a two-handed weapon or bow in the right hand takes the left hand too
		bool twoHanded = false;
		if (auto* w = rightUsed ? rightUsed->As<RE::TESObjectWEAP>() : nullptr) {
			const auto t = w->GetWeaponType();
			twoHanded = t == RE::WEAPON_TYPE::kTwoHandSword || t == RE::WEAPON_TYPE::kTwoHandAxe || t == RE::WEAPON_TYPE::kBow ||
			            t == RE::WEAPON_TYPE::kCrossbow;
		}
		if (!twoHanded) {
			equipHand(l.left, true);
		}
		if (l.ammo) {
			auto* ammo = RE::TESForm::LookupByID<RE::TESAmmo>(l.ammo);
			if (ammo && p->GetCurrentAmmo() != ammo) {
				if (Entry(inv, ammo)) {
					em->EquipObject(p, ammo, nullptr, 1, nullptr, false, false, false, true);
				} else if (auto* rep = Replacement(inv, ammo)) {
					em->EquipObject(p, rep, nullptr, 1, nullptr, false, false, false, true);
					replaced.push_back(NameOf(ammo) + " -> " + NameOf(rep));
				}
			}
		}
		if (a_draw && g_set.drawAfter && (!done.empty() || !replaced.empty())) {
			p->DrawWeaponMagicHands(true);
		}

		std::string msg;
		auto join = [](const std::vector<std::string>& v) {
			std::string s;
			for (const auto& x : v) {
				s += (s.empty() ? "" : ", ") + x;
			}
			return s;
		};
		if (!done.empty()) {
			msg = "Rearmed: " + join(done);
		}
		if (!replaced.empty()) {
			msg += (msg.empty() ? "Rearmed with replacements: " : "; replaced: ") + join(replaced);
		}
		if (!missing.empty()) {
			msg += (msg.empty() ? "" : "; ") + std::string("not found: ") + join(missing);
		}
		logger::info("{}", msg);
		if (g_set.notify && !msg.empty()) {
			RE::SendHUDMessage::ShowHUDMessage(msg.c_str(), nullptr, false);
		}
	}

	// ---------------------------------------------------------------- events
	class EquipSink : public RE::BSTEventSink<RE::TESEquipEvent>
	{
	public:
		RE::BSEventNotifyControl ProcessEvent(const RE::TESEquipEvent* a_event, RE::BSTEventSource<RE::TESEquipEvent>*) override
		{
			if (a_event && a_event->equipped && a_event->actor && a_event->actor->IsPlayerRef()) {
				auto* f = RE::TESForm::LookupByID(a_event->baseObject);
				if (f && (f->Is(RE::FormType::Weapon) || f->Is(RE::FormType::Spell) || f->Is(RE::FormType::Ammo) || IsShield(f))) {
					QueueSnapshot();
				}
			}
			return RE::BSEventNotifyControl::kContinue;
		}
	} g_equipSink;

	// ---------------------------------------------------------------- Rearm by where you look (version 3)
	bool ExcludedArrow(const RE::TESAmmo* a_ammo)
	{
		std::string n = a_ammo && a_ammo->GetName() ? a_ammo->GetName() : "";
		std::ranges::transform(n, n.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
		return n.find("mephala") != std::string::npos || n.find("last chance") != std::string::npos;
	}

	bool IsOneHanded(const RE::TESObjectWEAP* w)
	{
		const auto t = w->GetWeaponType();
		return t == RE::WEAPON_TYPE::kOneHandSword || t == RE::WEAPON_TYPE::kOneHandDagger || t == RE::WEAPON_TYPE::kOneHandAxe ||
		       t == RE::WEAPON_TYPE::kOneHandMace;
	}

	// how far above level the view at the centre of the screen points, in degrees (camera; the player's own aim if no camera).
	// Checked in SkyrimSE.exe 1.6.1170: NiCamera's world-to-camera matrix (+0xD2C910) takes the depth from the world
	// rotation's column 0 (entries 0x7C/0x88/0x94) and the screen up from column 1, so the view direction is column 0 and
	// its world Z (up) part is entry[2][0]. This is the camera the world is drawn with, in first and third person alike.
	float LookUpDegrees(RE::PlayerCharacter* p)
	{
		if (auto* cam = RE::Main::WorldRootCamera()) {
			const float z = cam->world.rotate.entry[2][0];  // the camera looks along its own +X (column 0)
			return std::asin(std::clamp(z, -1.0f, 1.0f)) * 57.29578f;
		}
		return -p->GetAngleX() * 57.29578f;  // the actor's pitch is negative when looking up
	}

	void PickUpRemembered(RE::PlayerCharacter* p)
	{
		Loadout l;
		{
			std::scoped_lock lk(g_lock);
			l = g_loadout;
		}
		for (const auto id : { l.right.form, l.left.form }) {
			auto* obj = RE::TESForm::LookupByID<RE::TESBoundObject>(id);
			if (obj && !obj->As<RE::SpellItem>()) {
				auto inv = p->GetInventory();
				if (!Entry(inv, obj)) {
					PickUpNearby(p, obj);
				}
			}
		}
	}

	RE::TESObjectWEAP* BestBow(RE::TESObjectREFR::InventoryItemMap& a_inv)
	{
		RE::TESObjectWEAP* bow = nullptr;
		for (auto& [obj, data] : a_inv) {
			auto* w = obj ? obj->As<RE::TESObjectWEAP>() : nullptr;
			if (w && data.first > 0 && w->GetPlayable() && w->IsBow() && (!bow || w->GetAttackDamage() > bow->GetAttackDamage())) {
				bow = w;
			}
		}
		return bow;
	}

	RE::TESAmmo* BestArrows(RE::TESObjectREFR::InventoryItemMap& a_inv)
	{
		RE::TESAmmo* arrows = nullptr;
		for (auto& [obj, data] : a_inv) {
			auto* am = obj ? obj->As<RE::TESAmmo>() : nullptr;
			if (am && data.first > 0 && am->GetPlayable() && !am->IsBolt() && !ExcludedArrow(am) &&
				(!arrows || am->GetRuntimeData().data.damage > arrows->GetRuntimeData().data.damage)) {
				arrows = am;
			}
		}
		return arrows;
	}

	void Rearm(bool a_draw = true)
	{
		auto* p = RE::PlayerCharacter::GetSingleton();
		auto* em = RE::ActorEquipManager::GetSingleton();
		auto* dom = RE::BGSDefaultObjectManager::GetSingleton();
		if (!p || !em || !dom || p->IsDead()) {
			return;
		}
		{
			std::scoped_lock lk(g_lock);
			g_quietUntil = std::chrono::steady_clock::now() + std::chrono::seconds(2);
		}
		PickUpRemembered(p);
		auto*       rightSlot = dom->GetObject<RE::BGSEquipSlot>(RE::DEFAULT_OBJECT::kRightHandEquip);
		auto*       leftSlot = dom->GetObject<RE::BGSEquipSlot>(RE::DEFAULT_OBJECT::kLeftHandEquip);
		const float up = LookUpDegrees(p);
		auto        inv = p->GetInventory();
		std::string msg;

		if (up >= g_set.lookUpDegrees) {
			if (auto* bow = BestBow(inv)) {
				auto* arrows = BestArrows(inv);
				em->EquipObject(p, bow, nullptr, 1, rightSlot, false, false, true, true);
				if (arrows) {
					em->EquipObject(p, arrows, nullptr, 1, nullptr, false, false, false, true);
				}
				msg = "Rearm (looking up): " + NameOf(bow) + (arrows ? ", " + NameOf(arrows) : std::string(", no arrows"));
			}
		} else {
			// the two best one-handed weapons: a second copy of the best counts as the second
			RE::TESObjectWEAP* first = nullptr;
			RE::TESObjectWEAP* second = nullptr;
			std::int32_t       firstCount = 0;
			for (auto& [obj, data] : inv) {
				auto* w = obj ? obj->As<RE::TESObjectWEAP>() : nullptr;
				if (!w || data.first <= 0 || !w->GetPlayable() || !IsOneHanded(w)) {
					continue;
				}
				if (!first || w->GetAttackDamage() > first->GetAttackDamage()) {
					second = first;
					first = w;
					firstCount = data.first;
				} else if (!second || w->GetAttackDamage() > second->GetAttackDamage()) {
					second = w;
				}
			}
			if (first && firstCount >= 2 && (!second || first->GetAttackDamage() >= second->GetAttackDamage())) {
				second = first;
			}
			if (first) {
				em->EquipObject(p, first, nullptr, 1, rightSlot, false, false, true, true);
				msg = "Rearm: " + NameOf(first);
				if (second) {
					em->EquipObject(p, second, nullptr, 1, leftSlot, false, false, true, true);
					msg += " and " + NameOf(second);
				}
			}
		}

		if (msg.empty()) {
			logger::info("looking {:.0f} degrees up: nothing of that kind carried - the remembered loadout", up);
			RearmRemembered(a_draw);
			return;
		}
		if (a_draw && g_set.drawAfter) {
			p->DrawWeaponMagicHands(true);
		}
		logger::info("looking {:.0f} degrees up: {}", up, msg);
		if (g_set.notify) {
			RE::SendHUDMessage::ShowHUDMessage(msg.c_str(), nullptr, false);
		}
	}

	// ---------------------------------------------------------------- instant rearm on an empty-handed press (version 4)
	RE::TESFaction* g_ostimSceneFaction = nullptr;  // OStim.esp 0xECA: OStim NG puts every scene actor in it, removes on end

	// something is ready in this hand: a weapon (not bare fists), a shield, a spell or a scroll. A torch does not count.
	bool HandReadied(const RE::TESForm* f)
	{
		if (!f) {
			return false;
		}
		if (auto* w = f->As<RE::TESObjectWEAP>()) {
			return w->GetWeaponType() != RE::WEAPON_TYPE::kHandToHandMelee;
		}
		return f->Is(RE::FormType::Spell) || f->Is(RE::FormType::Scroll) || IsShield(f);
	}

	bool HandsEmpty(RE::PlayerCharacter* p)
	{
		return !HandReadied(p->GetEquippedObject(false)) && !HandReadied(p->GetEquippedObject(true));
	}

	// the same rules for the press and the hold: not in a menu that pauses the game, not in dialogue, not while the game
	// has the fighting controls switched off (scenes, cutscenes), not dead, not in an OStim scene
	bool CanRearmNow(RE::PlayerCharacter* p, const char** a_why)
	{
		auto* ui = RE::UI::GetSingleton();
		auto* cm = RE::ControlMap::GetSingleton();
		if (!p || p->IsDead()) {
			*a_why = "dead";
			return false;
		}
		if (!ui || ui->GameIsPaused()) {
			*a_why = "game paused (menu open)";
			return false;
		}
		if (ui->IsMenuOpen(RE::DialogueMenu::MENU_NAME)) {
			*a_why = "in dialogue";
			return false;
		}
		if (cm && !cm->IsFightingControlsEnabled()) {
			*a_why = "fighting controls disabled";
			return false;
		}
		if (g_ostimSceneFaction && p->IsInFaction(g_ostimSceneFaction)) {
			*a_why = "in an OStim scene";
			return false;
		}
		return true;
	}

	// one of the remembered items is carried (or was just picked up from the ground), or a remembered spell is known
	bool RememberedAvailable(RE::PlayerCharacter* p)
	{
		Loadout l;
		{
			std::scoped_lock lk(g_lock);
			l = g_loadout;
		}
		auto inv = p->GetInventory();
		for (const auto id : { l.right.form, l.left.form }) {
			auto* form = id ? RE::TESForm::LookupByID(id) : nullptr;
			if (!form) {
				continue;
			}
			if (auto* spell = form->As<RE::SpellItem>(); spell && form->Is(RE::FormType::Spell)) {
				if (p->HasSpell(spell)) {
					return true;
				}
				continue;
			}
			if (auto* obj = form->As<RE::TESBoundObject>(); obj && Entry(inv, obj)) {
				return true;
			}
		}
		return false;
	}

	// equip at once; drawing is left to the game's own R and to DrawIfNotOut below
	void RearmInstant(RE::PlayerCharacter* p)
	{
		PickUpRemembered(p);
		if (RememberedAvailable(p)) {
			logger::info("R pressed with empty hands: the remembered loadout, at once");
			RearmRemembered(false);
		} else {
			logger::info("R pressed with empty hands: nothing remembered carried - by where you look, at once");
			Rearm(false);
		}
	}

	bool WeaponOut(RE::PlayerCharacter* p)
	{
		switch (p->AsActorState()->GetWeaponState()) {
		case RE::WEAPON_STATE::kWantToDraw:
		case RE::WEAPON_STATE::kDrawing:
		case RE::WEAPON_STATE::kDrawn:
			return true;
		default:
			return false;
		}
	}

	// after the game has handled the same R press (it may draw or sheathe): when the hands ended up sheathed or sheathing,
	// draw. a_onlyIfSheathing: the check right after the press, only acting when the game is putting them away.
	void DrawIfNotOut(bool a_onlyIfSheathing)
	{
		if (!g_set.drawAfter) {
			return;
		}
		SKSE::GetTaskInterface()->AddTask([a_onlyIfSheathing] {
			auto* p = RE::PlayerCharacter::GetSingleton();
			if (!p || p->IsDead() || HandsEmpty(p) || WeaponOut(p)) {
				return;
			}
			const auto st = p->AsActorState()->GetWeaponState();
			if (a_onlyIfSheathing && st == RE::WEAPON_STATE::kSheathed) {
				return;  // the game has not acted on the press: it will draw (or sheathe) on the release, checked then
			}
			logger::info("weapons not out after R (state {}): drawing", static_cast<std::uint32_t>(st));
			p->DrawWeaponMagicHands(true);
		});
	}

	// ---------------------------------------------------------------- look up + R: bow and arrows at once (version 5)
	bool BowInHand(RE::PlayerCharacter* p)
	{
		auto* f = p->GetEquippedObject(false);
		auto* w = f ? f->As<RE::TESObjectWEAP>() : nullptr;
		return w && (w->IsBow() || w->IsCrossbow());
	}

	std::atomic<std::uint32_t> g_bowWatch{ 0 };  // the running watch; a newer watch (or a finished one) ends an older one

	void EndBowWatch(std::uint32_t a_id)
	{
		auto expected = a_id;
		g_bowWatch.compare_exchange_strong(expected, a_id + 1);
	}

	// the game sheathes on the same press when something was drawn: wait until the bow is out, draw it once the hands are
	// sheathed (not while a draw or sheathe is still running), for up to 3 seconds
	void EnsureBowDrawn()
	{
		if (!g_set.drawAfter) {
			return;
		}
		const auto id = g_bowWatch += 2;
		std::thread([id] {
			for (int i = 0; i < 30 && g_bowWatch == id; ++i) {
				std::this_thread::sleep_for(std::chrono::milliseconds(100));
				SKSE::GetTaskInterface()->AddTask([id, i] {
					auto* p = RE::PlayerCharacter::GetSingleton();
					if (g_bowWatch != id) {
						return;
					}
					if (!p || p->IsDead()) {
						EndBowWatch(id);
						return;
					}
					if (!BowInHand(p)) {
						if (i >= 10) {
							logger::info("bow watch: no bow in the right hand after {} ms ({}): stopped", (i + 1) * 100, NameOf(p->GetEquippedObject(false)));
							EndBowWatch(id);
						}
						return;  // the equip may still be settling
					}
					const auto st = p->AsActorState()->GetWeaponState();
					if (st == RE::WEAPON_STATE::kDrawn) {
						logger::info("bow drawn after {} ms: right {}, left {}, arrows {}", (i + 1) * 100, NameOf(p->GetEquippedObject(false)),
							NameOf(p->GetEquippedObject(true)), NameOf(p->GetCurrentAmmo()));
						EndBowWatch(id);
						return;
					}
					if (st == RE::WEAPON_STATE::kSheathed) {
						const char* why = "";
						if (!CanRearmNow(p, &why)) {
							logger::info("bow watch: not drawing now ({}): stopped", why);
							EndBowWatch(id);
							return;
						}
						logger::info("bow not out after R ({} ms, sheathed): drawing", (i + 1) * 100);
						p->DrawWeaponMagicHands(true);
					}
				});
			}
			std::this_thread::sleep_for(std::chrono::milliseconds(200));  // let the last check run
			SKSE::GetTaskInterface()->AddTask([id] {
				auto* p = RE::PlayerCharacter::GetSingleton();
				if (g_bowWatch == id && p) {
					logger::info("bow watch ended after 3 s without the bow out: weapon state {}, right {}",
						static_cast<std::uint32_t>(p->AsActorState()->GetWeaponState()), NameOf(p->GetEquippedObject(false)));
					EndBowWatch(id);
				}
			});
		}).detach();
	}

	// returns true when the bow was equipped (this press is used)
	bool BowAtOnce(RE::PlayerCharacter* p, float a_up)
	{
		auto* em = RE::ActorEquipManager::GetSingleton();
		auto* dom = RE::BGSDefaultObjectManager::GetSingleton();
		if (!em || !dom) {
			return false;
		}
		auto  inv = p->GetInventory();
		auto* bow = BestBow(inv);
		if (!bow) {
			logger::info("R pressed looking up ({:.0f} deg): no bow carried - nothing changed", a_up);
			return false;
		}
		auto* arrows = BestArrows(inv);
		{
			std::scoped_lock lk(g_lock);
			g_quietUntil = std::chrono::steady_clock::now() + std::chrono::seconds(2);
		}
		logger::info("R pressed looking up ({:.0f} deg): bow and arrows at once - {} and {} (was: right {}, left {}, weapon state {})", a_up,
			NameOf(bow), arrows ? NameOf(arrows) : "no arrows", NameOf(p->GetEquippedObject(false)), NameOf(p->GetEquippedObject(true)),
			static_cast<std::uint32_t>(p->AsActorState()->GetWeaponState()));
		em->EquipObject(p, bow, nullptr, 1, dom->GetObject<RE::BGSEquipSlot>(RE::DEFAULT_OBJECT::kRightHandEquip), false, false, true, true);
		if (arrows && p->GetCurrentAmmo() != arrows) {
			em->EquipObject(p, arrows, nullptr, 1, nullptr, false, false, false, true);
		}
		if (g_set.notify) {
			const std::string msg = "Rearm (looking up): " + NameOf(bow) + (arrows ? ", " + NameOf(arrows) : std::string(", no arrows"));
			RE::SendHUDMessage::ShowHUDMessage(msg.c_str(), nullptr, false);
		}
		EnsureBowDrawn();
		return true;
	}

	class InputSink : public RE::BSTEventSink<RE::InputEvent*>
	{
	public:
		RE::BSEventNotifyControl ProcessEvent(RE::InputEvent* const* a_event, RE::BSTEventSource<RE::InputEvent*>*) override
		{
			auto* ue = RE::UserEvents::GetSingleton();
			for (auto* e = a_event ? *a_event : nullptr; e; e = e->next) {
				auto* b = e->AsButtonEvent();
				if (!b || !ue || b->QUserEvent() != ue->readyWeapon) {
					continue;
				}
				auto* p = RE::PlayerCharacter::GetSingleton();
				if (!p) {
					continue;
				}
				if (b->IsUp()) {
					fired_ = false;
					if (checkOnRelease_) {
						checkOnRelease_ = false;
						DrawIfNotOut(false);
					}
				} else if (b->IsDown()) {
					fired_ = false;
					checkOnRelease_ = false;
					// version 5: looking up - the bow at once, whatever is in the hands (a bow or crossbow in hand: as always)
					if (!BowInHand(p)) {
						const float up = LookUpDegrees(p);
						if (up >= g_set.lookUpDegrees) {
							const char* why = "";
							if (!CanRearmNow(p, &why)) {
								logger::info("R pressed looking up ({:.0f} deg): not now ({})", up, why);
								fired_ = true;
								continue;
							}
							if (BowAtOnce(p, up)) {
								fired_ = true;  // this press is used: the 3 s hold does not rearm a second time
								continue;
							}
						}
					}
					// version 4: empty hands - equip on the press itself, no hold
					if (HandsEmpty(p)) {
						const char* why = "";
						if (CanRearmNow(p, &why)) {
							fired_ = true;  // this press is used: the 3 s hold does not rearm a second time
							RearmInstant(p);
							if (!HandsEmpty(p)) {
								checkOnRelease_ = true;
								DrawIfNotOut(true);
							}
						} else {
							logger::info("R pressed with empty hands: not now ({})", why);
						}
					}
				} else if (b->IsHeld() && !fired_ && b->HeldDuration() >= g_set.holdSeconds) {
					fired_ = true;
					const char* why = "";
					if (CanRearmNow(p, &why)) {
						logger::info("Ready Weapon held {:.1f} s: rearming", b->HeldDuration());
						Rearm();
					} else {
						logger::info("Ready Weapon held {:.1f} s: not now ({})", b->HeldDuration(), why);
					}
				}
			}
			return RE::BSEventNotifyControl::kContinue;
		}

	private:
		bool fired_ = false;
		bool checkOnRelease_ = false;
	} g_inputSink;

	// ---------------------------------------------------------------- the co-save
	constexpr std::uint32_t kRecord = 'LOAD';
	constexpr std::uint32_t kRecordVersion = 1;

	void OnSave(SKSE::SerializationInterface* a_intfc)
	{
		Loadout l;
		{
			std::scoped_lock lk(g_lock);
			l = g_loadout;
		}
		if (!a_intfc->OpenRecord(kRecord, kRecordVersion)) {
			return;
		}
		for (const auto* h : { &l.right, &l.left }) {
			a_intfc->WriteRecordData(h->form);
			a_intfc->WriteRecordData(h->enchant);
			a_intfc->WriteRecordData(h->health);
		}
		a_intfc->WriteRecordData(l.ammo);
	}

	RE::FormID Resolve(SKSE::SerializationInterface* a_intfc, RE::FormID a_id)
	{
		RE::FormID out = 0;
		return a_id && a_intfc->ResolveFormID(a_id, out) ? out : 0;
	}

	void OnLoad(SKSE::SerializationInterface* a_intfc)
	{
		std::uint32_t type, version, length;
		Loadout       l;
		while (a_intfc->GetNextRecordInfo(type, version, length)) {
			if (type != kRecord || version != kRecordVersion) {
				continue;
			}
			for (auto* h : { &l.right, &l.left }) {
				a_intfc->ReadRecordData(h->form);
				a_intfc->ReadRecordData(h->enchant);
				a_intfc->ReadRecordData(h->health);
				h->form = Resolve(a_intfc, h->form);
				h->enchant = Resolve(a_intfc, h->enchant);
			}
			a_intfc->ReadRecordData(l.ammo);
			l.ammo = Resolve(a_intfc, l.ammo);
		}
		std::scoped_lock lk(g_lock);
		g_loadout = l;
		logger::info("loaded: right {:08X}, left {:08X}, ammo {:08X}", l.right.form, l.left.form, l.ammo);
	}

	void OnRevert(SKSE::SerializationInterface*)
	{
		std::scoped_lock lk(g_lock);
		g_loadout = {};
	}

	void OnMessage(SKSE::MessagingInterface::Message* a_msg)
	{
		switch (a_msg->type) {
		case SKSE::MessagingInterface::kDataLoaded:
			RE::ScriptEventSourceHolder::GetSingleton()->AddEventSink<RE::TESEquipEvent>(&g_equipSink);
			RE::BSInputDeviceManager::GetSingleton()->AddEventSink(&g_inputSink);
			if (auto* dh = RE::TESDataHandler::GetSingleton()) {
				g_ostimSceneFaction = dh->LookupForm<RE::TESFaction>(0xECA, "OStim.esp");
			}
			logger::info("OStim scene faction: {}", g_ostimSceneFaction ? "found" : "OStim.esp not loaded");
			logger::info("watching equips and the Ready Weapon key");
			break;
		case SKSE::MessagingInterface::kPostLoadGame:
		case SKSE::MessagingInterface::kNewGame:
			{
				bool empty;
				{
					std::scoped_lock lk(g_lock);
					empty = !g_loadout.any();
				}
				if (empty) {
					SKSE::GetTaskInterface()->AddTask([] { Snapshot(); });  // a save from before Rearm: what is in the hands now
				}
			}
			break;
		default:
			break;
		}
	}
}

SKSEPluginLoad(const SKSE::LoadInterface* a_skse)
{
	SKSE::Init(a_skse);
	logger::info("Rearm 5 loading; game runtime {}", REL::Module::get().version().string());
	LoadSettings();
	auto* ser = SKSE::GetSerializationInterface();
	ser->SetUniqueID('RARM');
	ser->SetSaveCallback(OnSave);
	ser->SetLoadCallback(OnLoad);
	ser->SetRevertCallback(OnRevert);
	SKSE::GetMessagingInterface()->RegisterListener(OnMessage);
	return true;
}
