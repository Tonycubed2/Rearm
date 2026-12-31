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
//
// Version 6: bInstantOnlyInCombat (Rearm.ini, default 0). At 1, both "at once" presses (empty hands; looking up) work only
// while the player is in combat. Out of combat a tap of R is the game's own R, whatever is in the hands; holding R for
// fHoldSeconds rearms at any time.
// Also version 6: sHotkey (Rearm.ini, default empty = the game's Ready Weapon key). With a key named there (G, F5, Mouse4,
// GamepadLB, ...), that key does everything Rearm does (press and hold) and the Ready Weapon key is left to the game.
// The game draws nothing on that key, so Rearm draws the weapons itself. It works only during normal play (the gameplay
// controls on top, nothing being typed), because the game gives such a key no meaning Rearm could go by.
//
// Version 7: Enhanced Mode (Rearm.ini bEnhancedMode, or F1 > Quick Draw Rearm; default off - everything above then works
// exactly as in version 6). The mod remembers the last 5 weapon sets (both hands and ammo, Sets.h). In combat, with
// weapons out, a tap of the key goes to the last set of the next kind (melee > ranged > magic), two quick taps skip one
// kind; holding it for fSheatheSeconds puts the weapons away, in and out of combat. The game acts on the press itself, so
// those presses are kept from it (ReadyWeaponHandler::ProcessButton, hooked in its vtable). Weapons put away, or out of
// combat: the press is the game's own. Empty hands and looking up work as above.
// A weapon knocked out of the hands is followed as the very object on the ground (vanilla disarm, 1.6.1170 +0x678C70, and
// the script function DropObject both go through Actor::DropObject; TESContainerChangedEvent then carries the FormID of
// the dropped reference), so it comes back from any distance and from below the floor as long as that object exists.
// Separately, bFollowerWeapons (default off): followers get a disarmed weapon back after a few seconds.
//
// Version 8 (Enhanced Mode): weapons that break. "Loot and Degradation" takes a broken weapon out of the bags in the middle
// of a fight, and Skyrim then puts something else in the hand. That is no longer taken for a new set, a set whose weapon is
// gone makes room first, and a tap that has nothing to go to says so. iSwitchMode (F1 page): a tap goes by
// type as before, or through the last 5 sets one after another. Every press, switch and change of the hands is in
// Rearm.log, and 1.5 seconds after a switch the hands are checked: wrong = tried once more.
//
// Version 9 (Enhanced Mode): bSwitchOutsideCombat (default 0): a tap switches outside combat too. bReplaceBroken (default 1):
// a weapon or shield that vanishes from the bags while it is in the hand (Loot and Degradation: RemoveItem) is replaced at
// once: another copy, else the best of its type, else the best for as many hands (bow: crossbow, else its set is forgotten and the next tap takes the newest one left).
// The damage is the one the inventory shows (PlayerCharacter::GetDamage). Not when three or more items go at once, when a script
// hands over another weapon for it, in menus, dialogue or OStim scenes. A disarm is no break: that has a reference in the world.
//
// Version 10 (Enhanced Mode): sRemoveKey (Delete) held + a tap of the key takes the set in the hands off the list; so does the
// Remove button on the F1 page (RemoveSet, main thread). The weapons stay in the hands. Such a set is barred: menus closing,
// loading and Rearm's own equips do not bring it back, only an equip of one of its items that is not Rearm's (EquipSink).
// Co-save: a record of its own ('BARR'), which older versions skip.
#include "PCH.h"

#include <SimpleIni.h>

#include "SKSEMenuFramework.h"
#include "Sets.h"

#undef GetObject  // windows.h maps it to GetObjectW

SKSEPluginInfo(
	.Version = REL::Version{ 10, 0, 0, 0 },
	.Name = "Rearm"sv,
	.Author = "tonycubed2"sv,
	.StructCompatibility = SKSE::StructCompatibility::Independent,
	.RuntimeCompatibility = SKSE::VersionIndependence::AddressLibrary)

namespace
{
	// ---------------------------------------------------------------- settings (Data\SKSE\Plugins\Rearm.ini)
	struct Settings
	{
		// atomic: the F1 page changes them while the game runs
		std::atomic<float> holdSeconds = 3.0f;
		std::atomic<float> pickUpRange = 1750.0f;  // game units (25 m); 0 = never pick up
		std::atomic<bool>  notify = true;
		std::atomic<bool>  drawAfter = true;
		std::atomic<float> lookUpDegrees = 25.0f;  // at least this far above level counts as looking up
		std::atomic<bool>  instantOnlyInCombat = false;  // the press that equips at once: only in combat
		// version 7
		std::atomic<bool>  enhanced = false;
		std::atomic<float> sheatheSeconds = 1.0f;  // Enhanced Mode: hold this long to put the weapons away
		std::atomic<float> doubleTapSeconds = 0.25f;  // Enhanced Mode: how long a tap waits for a second one
		std::atomic<bool>  followerWeapons = false;  // followers get a disarmed weapon back
		// version 8
		std::atomic<bool>  switchOutside = false;  // version 9: a tap switches outside combat too
		std::atomic<bool>  replaceBroken = true;  // version 9: a weapon that breaks in the hand is replaced at once
		std::atomic<int>   switchMode = 0;  // Enhanced Mode, a tap: 0 = by type (melee, ranged, magic), 1 = through the last sets
	} g_set;

	// ---------------------------------------------------------------- sHotkey: a key by its name
	struct Hotkey
	{
		bool             own = false;  // false: the game's Ready Weapon key
		RE::INPUT_DEVICE device = RE::INPUT_DEVICE::kKeyboard;
		std::uint32_t    code = 0;  // keyboard: scan code; mouse: button; gamepad: the XInput button bit (triggers 9 and 10)
		std::string      name;
	} g_key, g_removeKey{ true, RE::INPUT_DEVICE::kKeyboard, 0xD3, "Delete" };  // g_removeKey (version 10): own = there is one

	// letters and digits only, lower case: "Page Up", "page_up" and "PageUp" are the same key
	std::string KeyText(std::string_view a_text)
	{
		std::string o;
		for (const unsigned char c : a_text) {
			if (std::isalnum(c)) {
				o += static_cast<char>(std::tolower(c));
			}
		}
		return o;
	}

	bool ParseHotkey(const std::string& a_text, Hotkey& a_out)
	{
		using D = RE::INPUT_DEVICE;
		struct Name
		{
			std::string_view name;
			D                device;
			std::uint32_t    code;
		};
		static constexpr Name names[] = {
			// keyboard: DirectInput scan codes (DIK_*)
			{ "1", D::kKeyboard, 0x02 }, { "2", D::kKeyboard, 0x03 }, { "3", D::kKeyboard, 0x04 }, { "4", D::kKeyboard, 0x05 },
			{ "5", D::kKeyboard, 0x06 }, { "6", D::kKeyboard, 0x07 }, { "7", D::kKeyboard, 0x08 }, { "8", D::kKeyboard, 0x09 },
			{ "9", D::kKeyboard, 0x0A }, { "0", D::kKeyboard, 0x0B }, { "minus", D::kKeyboard, 0x0C }, { "equals", D::kKeyboard, 0x0D },
			{ "backspace", D::kKeyboard, 0x0E }, { "tab", D::kKeyboard, 0x0F },
			{ "q", D::kKeyboard, 0x10 }, { "w", D::kKeyboard, 0x11 }, { "e", D::kKeyboard, 0x12 }, { "r", D::kKeyboard, 0x13 },
			{ "t", D::kKeyboard, 0x14 }, { "y", D::kKeyboard, 0x15 }, { "u", D::kKeyboard, 0x16 }, { "i", D::kKeyboard, 0x17 },
			{ "o", D::kKeyboard, 0x18 }, { "p", D::kKeyboard, 0x19 }, { "leftbracket", D::kKeyboard, 0x1A }, { "rightbracket", D::kKeyboard, 0x1B },
			{ "enter", D::kKeyboard, 0x1C }, { "leftctrl", D::kKeyboard, 0x1D },
			{ "a", D::kKeyboard, 0x1E }, { "s", D::kKeyboard, 0x1F }, { "d", D::kKeyboard, 0x20 }, { "f", D::kKeyboard, 0x21 },
			{ "g", D::kKeyboard, 0x22 }, { "h", D::kKeyboard, 0x23 }, { "j", D::kKeyboard, 0x24 }, { "k", D::kKeyboard, 0x25 },
			{ "l", D::kKeyboard, 0x26 }, { "semicolon", D::kKeyboard, 0x27 }, { "apostrophe", D::kKeyboard, 0x28 },
			{ "leftshift", D::kKeyboard, 0x2A }, { "backslash", D::kKeyboard, 0x2B },
			{ "z", D::kKeyboard, 0x2C }, { "x", D::kKeyboard, 0x2D }, { "c", D::kKeyboard, 0x2E }, { "v", D::kKeyboard, 0x2F },
			{ "b", D::kKeyboard, 0x30 }, { "n", D::kKeyboard, 0x31 }, { "m", D::kKeyboard, 0x32 }, { "comma", D::kKeyboard, 0x33 },
			{ "period", D::kKeyboard, 0x34 }, { "slash", D::kKeyboard, 0x35 }, { "rightshift", D::kKeyboard, 0x36 },
			{ "leftalt", D::kKeyboard, 0x38 }, { "space", D::kKeyboard, 0x39 }, { "capslock", D::kKeyboard, 0x3A },
			{ "f1", D::kKeyboard, 0x3B }, { "f2", D::kKeyboard, 0x3C }, { "f3", D::kKeyboard, 0x3D }, { "f4", D::kKeyboard, 0x3E },
			{ "f5", D::kKeyboard, 0x3F }, { "f6", D::kKeyboard, 0x40 }, { "f7", D::kKeyboard, 0x41 }, { "f8", D::kKeyboard, 0x42 },
			{ "f9", D::kKeyboard, 0x43 }, { "f10", D::kKeyboard, 0x44 }, { "f11", D::kKeyboard, 0x57 }, { "f12", D::kKeyboard, 0x58 },
			{ "num0", D::kKeyboard, 0x52 }, { "num1", D::kKeyboard, 0x4F }, { "num2", D::kKeyboard, 0x50 }, { "num3", D::kKeyboard, 0x51 },
			{ "num4", D::kKeyboard, 0x4B }, { "num5", D::kKeyboard, 0x4C }, { "num6", D::kKeyboard, 0x4D }, { "num7", D::kKeyboard, 0x47 },
			{ "num8", D::kKeyboard, 0x48 }, { "num9", D::kKeyboard, 0x49 }, { "numplus", D::kKeyboard, 0x4E }, { "numminus", D::kKeyboard, 0x4A },
			{ "nummultiply", D::kKeyboard, 0x37 }, { "numdivide", D::kKeyboard, 0xB5 }, { "numperiod", D::kKeyboard, 0x53 },
			{ "numenter", D::kKeyboard, 0x9C }, { "rightctrl", D::kKeyboard, 0x9D }, { "rightalt", D::kKeyboard, 0xB8 },
			{ "home", D::kKeyboard, 0xC7 }, { "up", D::kKeyboard, 0xC8 }, { "pageup", D::kKeyboard, 0xC9 }, { "left", D::kKeyboard, 0xCB },
			{ "right", D::kKeyboard, 0xCD }, { "end", D::kKeyboard, 0xCF }, { "down", D::kKeyboard, 0xD0 }, { "pagedown", D::kKeyboard, 0xD1 },
			{ "insert", D::kKeyboard, 0xD2 }, { "delete", D::kKeyboard, 0xD3 },
			// mouse: the wheel is left out (it cannot be held)
			{ "mouse1", D::kMouse, 0 }, { "mouse2", D::kMouse, 1 }, { "mouse3", D::kMouse, 2 }, { "mouse4", D::kMouse, 3 },
			{ "mouse5", D::kMouse, 4 }, { "mouse6", D::kMouse, 5 }, { "mouse7", D::kMouse, 6 }, { "mouse8", D::kMouse, 7 },
			// gamepad: CommonLibSSE NG BSWin32GamepadDevice::Keys
			{ "gamepadup", D::kGamepad, 0x0001 }, { "gamepaddown", D::kGamepad, 0x0002 }, { "gamepadleft", D::kGamepad, 0x0004 },
			{ "gamepadright", D::kGamepad, 0x0008 }, { "gamepadstart", D::kGamepad, 0x0010 }, { "gamepadback", D::kGamepad, 0x0020 },
			{ "gamepadls", D::kGamepad, 0x0040 }, { "gamepadrs", D::kGamepad, 0x0080 }, { "gamepadlb", D::kGamepad, 0x0100 },
			{ "gamepadrb", D::kGamepad, 0x0200 }, { "gamepadlt", D::kGamepad, 0x0009 }, { "gamepadrt", D::kGamepad, 0x000A },
			{ "gamepada", D::kGamepad, 0x1000 }, { "gamepadb", D::kGamepad, 0x2000 }, { "gamepadx", D::kGamepad, 0x4000 },
			{ "gamepady", D::kGamepad, 0x8000 },
		};
		const auto key = KeyText(a_text);
		for (const auto& n : names) {
			if (n.name == key) {
				a_out = { true, n.device, n.code, a_text };
				return true;
			}
		}
		return false;
	}

	void LoadSettings()
	{
		CSimpleIniA ini;
		ini.SetUnicode();
		if (ini.LoadFile(L"Data\\SKSE\\Plugins\\Rearm.ini") < 0) {
			logger::info("Rearm.ini not found: defaults (hold {} s)", g_set.holdSeconds.load());
			return;
		}
		g_set.holdSeconds = std::clamp(static_cast<float>(ini.GetDoubleValue("General", "fHoldSeconds", 3.0)), 0.5f, 30.0f);
		g_set.pickUpRange = std::clamp(static_cast<float>(ini.GetDoubleValue("General", "fPickUpRange", 1750.0)), 0.0f, 10000.0f);
		g_set.notify = ini.GetBoolValue("General", "bNotify", true);
		g_set.drawAfter = ini.GetBoolValue("General", "bDrawAfter", true);
		g_set.lookUpDegrees = std::clamp(static_cast<float>(ini.GetDoubleValue("General", "fLookUpDegrees", 25.0)), 5.0f, 85.0f);
		g_set.instantOnlyInCombat = ini.GetBoolValue("General", "bInstantOnlyInCombat", false);
		g_set.enhanced = ini.GetBoolValue("General", "bEnhancedMode", false);
		g_set.sheatheSeconds = std::clamp(static_cast<float>(ini.GetDoubleValue("General", "fSheatheSeconds", 1.0)), 0.4f, 3.0f);
		g_set.doubleTapSeconds = std::clamp(static_cast<float>(ini.GetDoubleValue("General", "fDoubleTapSeconds", 0.25)), 0.1f, 0.6f);
		g_set.followerWeapons = ini.GetBoolValue("General", "bFollowerWeapons", false);
		g_set.switchOutside = ini.GetBoolValue("General", "bSwitchOutsideCombat", false);
		g_set.replaceBroken = ini.GetBoolValue("General", "bReplaceBroken", true);
		g_set.switchMode = ini.GetLongValue("General", "iSwitchMode", 0) == 1 ? 1 : 0;
		logger::info("settings: hold {} s, pick-up range {}, notifications {}, draw after {}, looking up from {} degrees, at once only in combat {}",
			g_set.holdSeconds.load(), g_set.pickUpRange.load(), g_set.notify.load(), g_set.drawAfter.load(), g_set.lookUpDegrees.load(),
			g_set.instantOnlyInCombat.load());
		logger::info("settings: Enhanced Mode {}, a tap switches {} (hold {} s to put away, double tap within {} s), followers get disarmed weapons back {}",
			g_set.enhanced.load(), g_set.switchMode == 1 ? "through the last sets" : "by type", g_set.sheatheSeconds.load(), g_set.doubleTapSeconds.load(), g_set.followerWeapons.load());
		logger::info("settings: switch outside combat too {}, replace a weapon that breaks {}", g_set.switchOutside.load(), g_set.replaceBroken.load());
		const std::string key = ini.GetValue("General", "sHotkey", "");
		if (KeyText(key).empty()) {
			logger::info("hotkey: the game's Ready Weapon key");
		} else if (ParseHotkey(key, g_key)) {
			logger::info("hotkey: {} (device {}, code 0x{:X}); the Ready Weapon key is left to the game", key, static_cast<int>(g_key.device), g_key.code);
		} else {
			logger::error("hotkey: '{}' is not a key name Rearm knows (the names are in Rearm.ini): the game's Ready Weapon key is used", key);
		}
		const std::string remove = ini.GetValue("General", "sRemoveKey", "Delete");
		if (KeyText(remove).empty()) {
			g_removeKey = {};
			logger::info("remove key: none");
		} else if (!ParseHotkey(remove, g_removeKey)) {
			logger::error("remove key: '{}' is not a key name Rearm knows (the names are in Rearm.ini): off", remove);
		} else if (g_key.own && g_key.device == g_removeKey.device && g_key.code == g_removeKey.code) {
			logger::error("remove key: {} is the hotkey itself: off", remove);
			g_removeKey = {};
		} else {
			logger::info("remove key: {} (device {}, code 0x{:X}), held with a tap of the key in Enhanced Mode", remove, static_cast<int>(g_removeKey.device), g_removeKey.code);
		}
	}

	// ---------------------------------------------------------------- the remembered loadout
	using Sets::Hand;
	using Sets::Loadout;

	std::mutex                            g_lock;
	Loadout                               g_loadout;
	std::chrono::steady_clock::time_point g_quietUntil{};  // our own equips are not remembered as the player's choice
	bool                                  g_snapshotQueued = false;
	std::chrono::steady_clock::time_point g_goneAt{};  // version 8: a weapon in use left the bags for good (broken, taken by a script)
	std::string                           g_goneName;

	void MarkHistory();  // version 7: the hands may have changed - look at them once they have settled
	void OurEquip();  // version 7: what is in the hands after this was put there by Rearm, not picked by the player
	bool RetrieveLost(RE::PlayerCharacter* p, RE::TESBoundObject* a_obj);  // version 7: the very weapon that was knocked away
	bool DroppedByPlayer(RE::FormID a_ref);  // version 7
	bool RestoreLast(RE::PlayerCharacter* p);  // version 7
	void OnUnequip(RE::Actor* a_actor, RE::FormID a_base);  // version 7
	void WatchHands();  // version 8
	bool HandsBarred(RE::PlayerCharacter* p);  // version 10
	void MarkChosen(RE::FormID a_item);  // version 10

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
		if (g_set.enhanced && HandsBarred(p)) {
			return;  // version 10: taken off the list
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
					if (g_set.enhanced && std::chrono::steady_clock::now() - g_goneAt < std::chrono::milliseconds(1500)) {
						return;  // version 8: put in the hand because the weapon broke, not chosen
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
	// a_notWorn (version 7): two of the same weapon - the copy that is in the other hand already is not the one to take
	RE::ExtraDataList* BestCopy(RE::InventoryEntryData* a_entry, const Hand& a_hand, bool a_notWorn = false)
	{
		if (!a_entry || !a_entry->extraLists) {
			return nullptr;
		}
		RE::ExtraDataList* best = nullptr;
		int                bestScore = -1;
		for (auto* xl : *a_entry->extraLists) {
			if (!xl || (a_notWorn && (xl->HasType(RE::ExtraDataType::kWorn) || xl->HasType(RE::ExtraDataType::kWornLeft)))) {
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
				if (g_set.enhanced && DroppedByPlayer(r->GetFormID())) {
					return RE::BSContainer::ForEachResult::kContinue;  // put down on purpose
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
	// disarmed items on the ground first
	void PickUpLoadout(RE::PlayerCharacter* p, const Loadout& l)
	{
		for (const auto id : { l.right.form, l.left.form }) {
			auto* obj = RE::TESForm::LookupByID<RE::TESBoundObject>(id);
			if (obj && !obj->As<RE::SpellItem>()) {
				auto         inv = p->GetInventory();
				std::int32_t count = 0;
				auto*        entry = Entry(inv, obj, &count);
				// two of the same, one of them knocked away: only the followed one is fetched
				const bool needTwo = g_set.enhanced && l.right.form == l.left.form && count < 2;
				if (!entry || needTwo) {
					if (!(g_set.enhanced && RetrieveLost(p, obj)) && !entry) {
						PickUpNearby(p, obj);
					}
				}
			}
		}
	}

	bool TwoHanded(const RE::TESForm* f)
	{
		auto* w = f ? f->As<RE::TESObjectWEAP>() : nullptr;
		if (!w) {
			return false;
		}
		const auto t = w->GetWeaponType();
		return t == RE::WEAPON_TYPE::kTwoHandSword || t == RE::WEAPON_TYPE::kTwoHandAxe || t == RE::WEAPON_TYPE::kBow ||
		       t == RE::WEAPON_TYPE::kCrossbow;
	}

	void UnequipHand(RE::PlayerCharacter* p, bool a_left);

	// a_exact (version 7): a hand that is empty in the loadout is emptied too. a_label starts the notice ("Rearmed: ...")
	// returns the items it asked for, replacements included (version 8: checked afterwards)
	Loadout EquipLoadout(RE::PlayerCharacter* p, const Loadout& l, bool a_draw, bool a_exact, const std::string& a_label, const std::string& a_say = {})
	{
		Loadout asked;
		auto* em = RE::ActorEquipManager::GetSingleton();
		auto* dom = RE::BGSDefaultObjectManager::GetSingleton();
		if (!em || !dom) {
			return asked;
		}
		auto* rightSlot = dom->GetObject<RE::BGSEquipSlot>(RE::DEFAULT_OBJECT::kRightHandEquip);
		auto* leftSlot = dom->GetObject<RE::BGSEquipSlot>(RE::DEFAULT_OBJECT::kLeftHandEquip);
		std::vector<std::string> done, replaced, missing;

		PickUpLoadout(p, l);
		if (a_exact && !TwoHanded(RE::TESForm::LookupByID(l.right.form)) && !TwoHanded(p->GetEquippedObject(false))) {
			// (a two-handed weapon empties the other hand by itself, and is replaced by whatever comes)
			if (!l.left.form) {
				UnequipHand(p, true);
			}
			if (!l.right.form) {
				UnequipHand(p, false);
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
			auto& want = a_left ? asked.left.form : asked.right.form;
			auto* slot = a_left ? leftSlot : rightSlot;
			// (a scroll is a SpellItem too, but it is carried: the sets of version 7 can hold one)
			if (auto* spell = a_exact && form->Is(RE::FormType::Scroll) ? nullptr : form->As<RE::SpellItem>()) {
				if (p->HasSpell(spell)) {
					if (p->GetEquippedObject(a_left) != spell) {
						em->EquipSpell(p, spell, slot);
					}
					want = spell->GetFormID();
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
				want = form->GetFormID();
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
				want = obj->GetFormID();
				em->EquipObject(p, obj, BestCopy(entry, h, a_exact && count >= 2), 1, IsShield(obj) ? nullptr : slot, false, false, true, true);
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
				want = rep->GetFormID();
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
		if (!TwoHanded(rightUsed)) {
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
		if (a_draw && (!done.empty() || !replaced.empty())) {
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
			msg = a_label + ": " + join(done);
		}
		if (!replaced.empty()) {
			msg += (msg.empty() ? a_label + " with replacements: " : std::string("; replaced: ")) + join(replaced);
		}
		if (!missing.empty()) {
			msg += (msg.empty() ? "" : "; ") + std::string("not found: ") + join(missing);
		}
		logger::info("{}", msg);
		if (!a_say.empty()) {
			msg = a_say;  // version 9
		}
		if (g_set.notify && !msg.empty()) {
			RE::SendHUDMessage::ShowHUDMessage(msg.c_str(), nullptr, false);
		}
		return asked;
	}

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
		OurEquip();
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
		EquipLoadout(p, l, a_draw && g_set.drawAfter, false, "Rearmed");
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
					if (!f->Is(RE::FormType::Ammo)) {
						MarkChosen(a_event->baseObject);
					}
					QueueSnapshot();
					MarkHistory();
					if (g_set.enhanced && !f->Is(RE::FormType::Ammo)) {
						WatchHands();
					}
				}
			} else if (a_event && !a_event->equipped && a_event->actor && (g_set.enhanced || g_set.followerWeapons)) {
				auto* f = RE::TESForm::LookupByID(a_event->baseObject);
				auto* actor = a_event->actor->As<RE::Actor>();
				if (actor && f && (f->Is(RE::FormType::Weapon) || IsShield(f))) {
					OnUnequip(actor, a_event->baseObject);  // maybe a disarm: the dropped item is reported next
					if (g_set.enhanced && actor->IsPlayerRef()) {
						WatchHands();
					}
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
		PickUpLoadout(p, l);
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
		OurEquip();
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
		// an own hotkey has no meaning to the game, so menus that do not pause (and typing) are ruled out here
		if (g_key.own) {
			if (!cm) {
				*a_why = "no control map";
				return false;
			}
			const auto& rt = cm->GetRuntimeData();
			if (rt.textEntryCount > 0) {
				*a_why = "typing";
				return false;
			}
			if (rt.contextPriorityStack.empty() || rt.contextPriorityStack.back() != RE::UserEvents::INPUT_CONTEXT_ID::kGameplay) {
				*a_why = "a menu is open";
				return false;
			}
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
		if (g_set.enhanced && RestoreLast(p)) {
			logger::info("key pressed with empty hands: the last set, at once");
			return;
		}
		PickUpRemembered(p);
		if (RememberedAvailable(p)) {
			logger::info("key pressed with empty hands: the remembered loadout, at once");
			RearmRemembered(false);
		} else {
			logger::info("key pressed with empty hands: nothing remembered carried - by where you look, at once");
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
			logger::info("key pressed looking up ({:.0f} deg): no bow carried - nothing changed", a_up);
			return false;
		}
		auto* arrows = BestArrows(inv);
		{
			std::scoped_lock lk(g_lock);
			g_quietUntil = std::chrono::steady_clock::now() + std::chrono::seconds(2);
		}
		OurEquip();
		logger::info("key pressed looking up ({:.0f} deg): bow and arrows at once - {} and {} (was: right {}, left {}, weapon state {})", a_up,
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

	// ================================================================ Enhanced Mode (version 7)
	using Clock = std::chrono::steady_clock;
	using Sets::Kind;

	std::chrono::milliseconds Ms(float a_seconds) { return std::chrono::milliseconds(static_cast<int>(a_seconds * 1000.0f)); }

	// one weapon that was knocked away: the reference lying in the world
	struct Lost
	{
		RE::FormID        ref = 0;
		RE::FormID        base = 0;
		RE::FormID        actor = 0;  // who had it (the player: 0x14)
		Clock::time_point when{};
		bool              confirmed = false;  // it came out of a hand (not just out of the bags)
		bool              left = false;  // seen in the left hand (followers: goes back there)
	};
	struct Unequip
	{
		RE::FormID        actor = 0, base = 0;
		Clock::time_point when{};
	};
	// what one press of the key means, decided once by whoever sees the press first (the game's handler or our input sink)
	struct Press
	{
		bool              valid = false;
		Clock::time_point when{};
		bool              takes = false;  // Enhanced Mode uses this press; the game does not get it
		bool              out = false;  // weapons were out when it was pressed
		bool              empty = false;  // nothing in the hands
		std::string       why;  // version 8: why Enhanced Mode does not use it
		bool              remove = false;  // version 10: the remove key is held
	};
	// version 8: after a switch the hands are looked at again
	struct Check
	{
		bool              active = false;
		bool              seen = false;  // the hands were right for a moment
		bool              retried = false;
		Clock::time_point at{};
		Loadout           set;  // what was to be equipped
		Loadout           asked;  // the items it came down to (replacements)
		std::string       label;
	};

	// version 9: a weapon that is gone from the hand, waiting to be replaced
	struct Broken
	{
		bool                    active = false;
		bool                    out = false;  // weapons were drawn
		std::vector<RE::FormID> forms;
		Loadout                 was;  // the hands before
		Clock::time_point       at{}, busyUntil{}, giveUp{};
	};
	struct Moved
	{
		RE::FormID        base = 0;
		Clock::time_point when{};
	};

	// all of it under g_lock (input, script events and SKSE tasks do not always run on the same thread)
	struct Enhanced
	{
		std::vector<Sets::Set> sets;  // newest first
		std::vector<Lost>      lost;  // the player's, newest first
		std::vector<Lost>      waiting;  // dropped, not known yet whether out of a hand
		std::vector<Lost>      followers;  // to be given back
		std::vector<Unequip>   unequips;
		std::vector<RE::FormID> droppedByPlayer;
		Press                  press;
		int                    taps = 0;  // taps counted, waiting for one more
		Clock::time_point      tapsUntil{};
		int                    cycle = 0;  // taps to act on as soon as the hands are free (no swing, no draw running)
		Clock::time_point      cycleUntil{};
		bool                   drawWatch = false;  // our swap: keep the weapons out until it has settled
		Clock::time_point      drawFrom{}, drawUntil{};
		bool                   history = false;  // read the hands once they have settled
		Clock::time_point      historyAt{};
		bool                   ours = false;  // Rearm equipped something: that is not a new choice of the player
		bool                   oursRead = false;  // what Rearm put in the hands: anything else later is the player's choice
		Clock::time_point      oursAt{};
		RE::FormID             oursRight = 0, oursLeft = 0;
		Clock::time_point      menuClosed{};
		Check                  check;
		Broken                 broken;  // version 9
		bool                   leftover = false;  // version 9: a weapon broke without a replacement, the hands hold nothing that was chosen
		std::vector<Moved>     removed, added;  // version 9: weapons and armour that left or entered the bags just now
		bool                   handsDue = false;  // version 8: the hands may have changed: compare and log
		Clock::time_point      handsAt{};
		RE::FormID             handRight = 0, handLeft = 0;  // as last logged
		Clock::time_point      stayNotice{};
		std::vector<Sets::Barred> barred;  // version 10: sets the player took off the list
		int                    gap = -1;  // version 10: where the set in the hands was in the order before it was taken off
		Loadout                page;  // version 10: what is in the hands, for the F1 page
		bool                   cursorValid = false;  // version 8: the set our last switch went to; a choice of the player ends it
		Loadout                cursor;
	} g_e;

	constexpr RE::FormID kPlayer = 0x14;

	void StartTicker();

	bool ItemMenuOpen()
	{
		auto* ui = RE::UI::GetSingleton();
		if (!ui) {
			return false;
		}
		for (const auto name : { RE::InventoryMenu::MENU_NAME, RE::ContainerMenu::MENU_NAME, RE::FavoritesMenu::MENU_NAME, RE::MagicMenu::MENU_NAME,
				 RE::BarterMenu::MENU_NAME, RE::GiftMenu::MENU_NAME, RE::CraftingMenu::MENU_NAME }) {
			if (ui->IsMenuOpen(name)) {
				return true;
			}
		}
		return false;
	}

	bool IsItemMenu(const RE::BSFixedString& a_name)
	{
		for (const auto name : { RE::InventoryMenu::MENU_NAME, RE::ContainerMenu::MENU_NAME, RE::FavoritesMenu::MENU_NAME, RE::MagicMenu::MENU_NAME,
				 RE::BarterMenu::MENU_NAME, RE::GiftMenu::MENU_NAME, RE::CraftingMenu::MENU_NAME }) {
			if (name == a_name.c_str()) {
				return true;
			}
		}
		return false;
	}

	bool BeastForm()
	{
		auto* mc = RE::MenuControls::GetSingleton();
		return mc && mc->InBeastForm();
	}

	// ---------------------------------------------------------------- the sets
	bool IsWeapon(const RE::TESForm* f)
	{
		auto* w = f ? f->As<RE::TESObjectWEAP>() : nullptr;
		return w && !w->IsStaff() && w->GetWeaponType() != RE::WEAPON_TYPE::kHandToHandMelee;
	}

	// a weapon in either hand decides (with a spell in the other hand it is still melee); staffs, spells and scrolls are magic
	Kind KindOf(const RE::TESForm* a_right, const RE::TESForm* a_left)
	{
		for (const auto* f : { a_right, a_left }) {
			auto* w = IsWeapon(f) ? f->As<RE::TESObjectWEAP>() : nullptr;
			if (w) {
				return w->IsBow() || w->IsCrossbow() ? Kind::kRanged : Kind::kMelee;
			}
		}
		for (const auto* f : { a_right, a_left }) {
			if (f && (f->Is(RE::FormType::Spell) || f->Is(RE::FormType::Scroll) || f->Is(RE::FormType::Weapon)) && HandReadied(f)) {
				return Kind::kMagic;
			}
		}
		return Kind::kNone;  // nothing, or only a shield (the weapon beside it was knocked away or put away)
	}
	Kind KindOf(const Loadout& l) { return KindOf(RE::TESForm::LookupByID(l.right.form), RE::TESForm::LookupByID(l.left.form)); }

	const char* KindName(Kind k)
	{
		switch (k) {
		case Kind::kMelee:
			return "Melee";
		case Kind::kRanged:
			return "Ranged";
		case Kind::kMagic:
			return "Magic";
		default:
			return "Nothing";
		}
	}

	// the item the set is about: the weapon (not the shield or spell beside it), else what is there
	RE::FormID MainOf(const Loadout& l)
	{
		for (const auto id : { l.right.form, l.left.form }) {
			if (id && IsWeapon(RE::TESForm::LookupByID(id))) {
				return id;
			}
		}
		return l.right.form ? l.right.form : l.left.form;
	}

	std::string SetText(const Loadout& l)
	{
		return NameOf(RE::TESForm::LookupByID(l.right.form)) + " / " + NameOf(RE::TESForm::LookupByID(l.left.form)) +
		       (l.ammo ? " + " + NameOf(RE::TESForm::LookupByID(l.ammo)) : std::string());
	}

	bool IsBoundWeapon(const RE::TESForm* f)
	{
		auto* w = f ? f->As<RE::TESObjectWEAP>() : nullptr;
		return w && w->IsBound();
	}

	bool Carried(RE::PlayerCharacter* p, RE::TESObjectREFR::InventoryItemMap& a_inv, RE::FormID a_id)
	{
		auto* f = a_id ? RE::TESForm::LookupByID(a_id) : nullptr;
		if (f && f->Is(RE::FormType::Spell)) {
			return p->HasSpell(f->As<RE::SpellItem>());
		}
		auto* obj = f ? f->As<RE::TESBoundObject>() : nullptr;
		return obj && Entry(a_inv, obj);
	}

	// what is in the hands, as a set. Kind::kNone: nothing that makes one
	Sets::Set HandsSet(RE::PlayerCharacter* p)
	{
		auto* right = p->GetEquippedObject(false);
		auto* left = p->GetEquippedObject(true);
		if (BeastForm() || (g_ostimSceneFaction && p->IsInFaction(g_ostimSceneFaction)) || IsBoundWeapon(right) || IsBoundWeapon(left)) {
			return {};
		}
		Sets::Set s;
		s.kind = KindOf(right, left);
		if (s.kind == Kind::kNone) {
			return {};
		}
		if (HandReadied(right)) {
			s.l.right = ReadHand(p, false);
		}
		if (HandReadied(left) && !TwoHanded(right)) {
			s.l.left = ReadHand(p, true);
		}
		if (s.kind == Kind::kRanged) {
			if (auto* a = p->GetCurrentAmmo()) {
				s.l.ammo = a->GetFormID();
			}
		}
		return s;
	}

	bool HandsBarred(RE::PlayerCharacter* p)
	{
		const auto       s = HandsSet(p);
		std::scoped_lock lk(g_lock);
		return s.kind != Kind::kNone && Sets::IsBarred(g_e.barred, s.l);
	}

	// what is in the hands becomes the newest set
	void RecordSet(RE::PlayerCharacter* p)
	{
		const auto s = HandsSet(p);
		if (s.kind == Kind::kNone) {
			return;
		}
		auto             inv = p->GetInventory();
		std::scoped_lock lk(g_lock);
		if (!Sets::MayRecord(g_e.barred, s.l)) {
			logger::info("set: {} was taken off the list and not equipped again since: stays off", SetText(s.l));
			return;
		}
		g_e.gap = -1;
		const bool known = !g_e.sets.empty() && Sets::Same(g_e.sets.front().l, s.l);
		g_e.cursorValid = false;  // the order starts again with this one
		g_e.leftover = false;
		Sets::Push(g_e.sets, s, [&](const Sets::Set& x) { return Carried(p, inv, MainOf(x.l)); });
		if (!known) {
			logger::info("set: {} - {} ({} remembered)", KindName(s.kind), SetText(s.l), g_e.sets.size());
		}
	}

	// version 10: the player (not Rearm, not the loading of a save) equipped an item: a set with it that was taken off may come back
	Clock::time_point g_loadedAt{};
	void MarkChosen(RE::FormID a_item)
	{
		auto*            p = RE::PlayerCharacter::GetSingleton();
		const auto       now = Clock::now();
		std::scoped_lock lk(g_lock);
		const auto&      c = g_e.check;
		const bool       ours = now < g_quietUntil && (!c.active || c.asked.right.form == a_item || c.asked.left.form == a_item);
		if (g_e.barred.empty() || ours || now - g_loadedAt < 3s || now - g_goneAt < 1500ms || (p && g_ostimSceneFaction && p->IsInFaction(g_ostimSceneFaction))) {
			return;
		}
		Sets::Chosen(g_e.barred, a_item);
	}

	void MarkHistory()
	{
		{
			std::scoped_lock lk(g_lock);
			g_e.history = true;
			g_e.historyAt = Clock::now() + 400ms;
		}
		StartTicker();
	}

	void OurEquip()
	{
		{
			std::scoped_lock lk(g_lock);
			g_e.ours = true;
			g_e.oursRead = false;
			g_e.leftover = false;
			g_e.gap = -1;
			if (std::exchange(g_e.broken.active, false)) {
				logger::info("replacing: not done, another equip came first");
			}
			g_e.cursorValid = false;  // SwapTo sets it again: only a switch to a set has a place in the order
			g_e.oursAt = Clock::now() + 120ms;
		}
		MarkHistory();  // clears it again once the hands have settled, also when nothing had to be equipped
	}

	// version 8: every change of the hands gets a line in the log, with whoever is known to be behind it
	void WatchHands()
	{
		{
			std::scoped_lock lk(g_lock);
			g_e.handsDue = true;
			g_e.handsAt = Clock::now() + 450ms;
		}
		StartTicker();
	}

	void LogHands(RE::PlayerCharacter* p)
	{
		auto*       right = p->GetEquippedObject(false);
		auto*       left = p->GetEquippedObject(true);
		const auto  r = right ? right->GetFormID() : 0;
		const auto  l = left ? left->GetFormID() : 0;
		RE::FormID  wasRight = 0, wasLeft = 0;
		std::string by = "by you or another mod";
		{
			std::scoped_lock lk(g_lock);
			if (r == g_e.handRight && l == g_e.handLeft) {
				return;
			}
			const auto now = Clock::now();
			if (now - g_goneAt < 2s) {
				by = "because " + g_goneName + " is gone";
			} else if (now < g_quietUntil) {
				by = "by Rearm";
			} else if (now - g_e.menuClosed < 2s) {
				by = "in a menu";
			}
			wasRight = std::exchange(g_e.handRight, r);
			wasLeft = std::exchange(g_e.handLeft, l);
		}
		logger::info("hands: right {} -> {}, left {} -> {} ({})", NameOf(RE::TESForm::LookupByID(wasRight)), NameOf(right),
			NameOf(RE::TESForm::LookupByID(wasLeft)), NameOf(left), by);
	}

	// the hands have settled (or are about to be changed): a new choice of the player becomes the newest set. What Rearm
	// equipped itself is none, but a weapon picked right after it is (a hand holds something Rearm did not put there)
	void SettleHistory(RE::PlayerCharacter* p)
	{
		auto*      right = p->GetEquippedObject(false);
		auto*      left = p->GetEquippedObject(true);
		const auto r = right ? right->GetFormID() : 0;
		const auto l = left ? left->GetFormID() : 0;
		bool       look = false;
		{
			std::scoped_lock lk(g_lock);
			if (!g_e.history) {
				return;
			}
			look = !g_e.ours || (g_e.oursRead && ((r && r != g_e.oursRight) || (l && l != g_e.oursLeft)));
			g_e.history = g_e.ours = false;
			if (look && g_set.enhanced && Clock::now() - g_goneAt < 1500ms) {
				look = false;  // version 8: Skyrim or a mod filled the hand of a weapon that broke. That is not a choice
				logger::info("{} is gone: {} / {} not taken for a new set", g_goneName, NameOf(right), NameOf(left));
			}
		}
		if (look && !ItemMenuOpen()) {
			RecordSet(p);
			// also the last loadout; not when only a shield is left (its weapon was just knocked away)
			if (g_set.enhanced && KindOf(right, left) != Kind::kNone) {
				Snapshot();
			}
		}
	}

	// ---------------------------------------------------------------- weapons knocked out of a hand
	bool DroppedByPlayer(RE::FormID a_ref)
	{
		std::scoped_lock lk(g_lock);
		return std::ranges::find(g_e.droppedByPlayer, a_ref) != g_e.droppedByPlayer.end();
	}

	// the dropped object, when it is still there for the taking. a_gone: it never will be again
	RE::TESObjectREFR* LostRef(const Lost& a_lost, RE::Actor* a_for, bool& a_gone)
	{
		auto* f = RE::TESForm::LookupByID(a_lost.ref);
		auto* r = f ? f->AsReference() : nullptr;
		// picked up by anyone: the game deletes or disables it. A dynamic ID may be in use again by something else
		a_gone = !r || r->As<RE::Actor>() || !r->GetBaseObject() || r->GetBaseObject()->GetFormID() != a_lost.base || r->IsDeleted() || r->IsDisabled() ||
		         r->IsMarkedForDeletion();
		if (a_gone) {
			return nullptr;
		}
		auto* owner = r->GetOwner();
		if (owner && owner != a_for && owner != a_for->GetActorBase()) {
			a_gone = true;  // someone else's (a stolen weapon): left alone
			return nullptr;
		}
		return r;
	}

	std::int32_t CountOf(RE::Actor* a, RE::TESBoundObject* a_obj)
	{
		auto inv = a->GetInventory([a_obj](RE::TESBoundObject& o) { return &o == a_obj; });
		auto it = inv.find(a_obj);
		return it == inv.end() ? 0 : it->second.first;
	}

	bool RetrieveLost(RE::PlayerCharacter* p, RE::TESBoundObject* a_obj)
	{
		std::vector<Lost> all;
		{
			std::scoped_lock lk(g_lock);
			all = g_e.lost;
		}
		for (const auto& l : all) {
			if (l.base != a_obj->GetFormID()) {
				continue;
			}
			bool gone = false;
			bool got = false;
			if (auto* r = LostRef(l, p, gone)) {
				RE::NiPointer<RE::TESObjectREFR> keep(r);
				const float                      dist = r->GetPosition().GetDistance(p->GetPosition());
				const float                      dz = r->GetPositionZ() - p->GetPositionZ();
				const auto                       before = CountOf(p, a_obj);
				p->PickUpObject(r, 1, false, false);
				got = CountOf(p, a_obj) > before;
				logger::info("{} {:08X} knocked away: {} ({:.0f} away, {:.0f} {})", NameOf(a_obj), l.ref, got ? "fetched" : "could not be fetched", dist,
					std::abs(dz), dz < 0 ? "below" : "above");
			} else if (gone) {
				logger::info("{} {:08X} knocked away: no longer there", NameOf(a_obj), l.ref);
			}
			{
				// fetched, gone, or the game would not hand it over: forgotten in every case, or each tap would try again
				// instead of switching
				std::scoped_lock lk(g_lock);
				std::erase_if(g_e.lost, [&](const Lost& x) { return x.ref == l.ref; });
			}
			if (got) {
				return true;
			}
		}
		return false;
	}

	bool CanFetch(RE::PlayerCharacter* p, RE::FormID a_base)
	{
		std::vector<Lost> all;
		{
			std::scoped_lock lk(g_lock);
			all = g_e.lost;
		}
		bool gone = false;
		return a_base && std::ranges::any_of(all, [&](const Lost& l) { return l.base == a_base && LostRef(l, p, gone); });
	}

	// a weapon of the last loadout was knocked away and can be fetched
	bool LostFromLoadout(RE::PlayerCharacter* p)
	{
		Loadout l;
		{
			std::scoped_lock lk(g_lock);
			l = g_loadout;
		}
		for (const bool left : { false, true }) {
			const auto id = left ? l.left.form : l.right.form;
			auto*      now = p->GetEquippedObject(left);
			if (id && (!now || now->GetFormID() != id) && CanFetch(p, id)) {
				return true;
			}
		}
		return false;
	}

	void Remember(std::vector<Lost>& a_list, const Lost& a_lost)
	{
		std::erase_if(a_list, [&](const Lost& x) { return x.ref == a_lost.ref; });
		a_list.insert(a_list.begin(), a_lost);
		if (a_list.size() > 16) {
			a_list.pop_back();
		}
	}

	// g_lock is held
	void Confirm(Lost a_lost)
	{
		a_lost.confirmed = true;
		a_lost.when = Clock::now();
		Remember(a_lost.actor == kPlayer ? g_e.lost : g_e.followers, a_lost);
		logger::info("{:08X} was disarmed: {} is reference {:08X}", a_lost.actor, NameOf(RE::TESForm::LookupByID(a_lost.base)), a_lost.ref);
	}

	void OnUnequip(RE::Actor* a_actor, RE::FormID a_base)
	{
		const auto id = a_actor->GetFormID();
		if (!(id == kPlayer ? g_set.enhanced.load() : g_set.followerWeapons && a_actor->IsPlayerTeammate())) {
			return;
		}
		const auto       now = Clock::now();
		std::scoped_lock lk(g_lock);
		std::erase_if(g_e.unequips, [&](const Unequip& u) { return now - u.when > 1s; });
		g_e.unequips.push_back({ id, a_base, now });
		for (auto it = g_e.waiting.begin(); it != g_e.waiting.end(); ++it) {
			if (it->actor == id && it->base == a_base && now - it->when < 1s) {
				Confirm(*it);
				g_e.waiting.erase(it);
				break;
			}
		}
	}

	// version 8: an item left the player's bags and is nowhere (Loot and Degradation breaks weapons like this: RemoveItem)
	void Gone(RE::FormID a_base)
	{
		auto* f = RE::TESForm::LookupByID(a_base);
		auto* p = RE::PlayerCharacter::GetSingleton();
		if (!f || !p || !(f->Is(RE::FormType::Weapon) || IsShield(f)) || IsBoundWeapon(f)) {
			return;
		}
		const bool       held = p->GetEquippedObject(false) == f || p->GetEquippedObject(true) == f;
		const auto       now = Clock::now();
		std::scoped_lock lk(g_lock);
		if (!held && !std::ranges::any_of(g_e.unequips, [&](const Unequip& u) { return u.actor == kPlayer && u.base == a_base && now - u.when < 1s; })) {
			return;
		}
		g_goneAt = now;
		g_goneName = NameOf(f);
		g_e.check.active = false;
		if (g_set.replaceBroken) {
			auto& b = g_e.broken;
			if (!b.active) {
				b = {};
				// the hands as they were: the last ones seen settled (the loadout knows the copies, too)
				const auto has = [&](RE::FormID r, RE::FormID l) { return r == a_base || l == a_base; };
				const bool same = g_loadout.right.form == g_e.handRight && (g_loadout.left.form == g_e.handLeft || TwoHanded(RE::TESForm::LookupByID(g_e.handRight)));
				if (same || !has(g_e.handRight, g_e.handLeft)) {
					b.was = g_loadout;
				} else {
					b.was.right.form = g_e.handRight;
					b.was.left.form = g_e.handLeft;
				}
				if (TwoHanded(RE::TESForm::LookupByID(b.was.right.form))) {
					b.was.left = {};
				}
				b.out = WeaponOut(p);
				b.active = true;
				logger::info("replacing: the hands were {}, weapons {}", SetText(b.was), b.out ? "out" : "put away");
			}
			b.forms.push_back(a_base);
			b.at = now + 300ms;  // long enough to see whether a script is emptying the bags or exchanging the item
			b.busyUntil = now + 500ms;
			b.giveUp = now + 6s;
		}
		logger::info("{} was in your hands and is gone from your bags: broken, or taken by a script (not dropped, nothing to fetch)", g_goneName);
	}

	class ContainerSink : public RE::BSTEventSink<RE::TESContainerChangedEvent>
	{
	public:
		RE::BSEventNotifyControl ProcessEvent(const RE::TESContainerChangedEvent* e, RE::BSTEventSource<RE::TESContainerChangedEvent>*) override
		{
			if (!e || !(g_set.enhanced || g_set.followerWeapons)) {
				return RE::BSEventNotifyControl::kContinue;
			}
			// declared as a handle, but the game puts the reference's FormID here (1.6.1170 +0x22B83B and +0x239EC2)
			RE::FormID ref = 0;
			static_assert(sizeof(e->reference) == sizeof(ref));
			std::memcpy(&ref, &e->reference, sizeof(ref));
			if (g_set.enhanced && (e->oldContainer == kPlayer) != (e->newContainer == kPlayer)) {
				auto* f = RE::TESForm::LookupByID(e->baseObj);
				if (f && (f->Is(RE::FormType::Weapon) || f->Is(RE::FormType::Armor))) {
					std::scoped_lock lk(g_lock);
					auto&            list = e->oldContainer == kPlayer ? g_e.removed : g_e.added;
					std::erase_if(list, [](const Moved& m) { return Clock::now() - m.when > 3s; });
					if (list.size() < 32) {
						list.push_back({ e->baseObj, Clock::now() });
					}
				}
			}
			if (!ref && !e->newContainer && e->oldContainer == kPlayer && g_set.enhanced && !ItemMenuOpen()) {
				Gone(e->baseObj);
				StartTicker();
			}
			if (!ref) {
				return RE::BSEventNotifyControl::kContinue;
			}
			if (e->newContainer) {  // somebody has it now
				std::scoped_lock lk(g_lock);
				for (auto* list : { &g_e.lost, &g_e.followers, &g_e.waiting }) {
					std::erase_if(*list, [&](const Lost& x) { return x.ref == ref; });
				}
				std::erase(g_e.droppedByPlayer, ref);
				return RE::BSEventNotifyControl::kContinue;
			}
			auto* base = RE::TESForm::LookupByID(e->baseObj);
			if (!base || !(base->Is(RE::FormType::Weapon) || IsShield(base))) {
				return RE::BSEventNotifyControl::kContinue;
			}
			auto* a = RE::TESForm::LookupByID<RE::Actor>(e->oldContainer);
			if (!a || a->IsDead()) {
				return RE::BSEventNotifyControl::kContinue;
			}
			const auto now = Clock::now();
			const bool player = a->IsPlayerRef();
			bool       menu = ItemMenuOpen();
			{
				std::scoped_lock lk(g_lock);
				menu = menu || now - g_e.menuClosed < 500ms;
				if (player && menu) {  // put down by hand
					g_e.droppedByPlayer.push_back(ref);
					if (g_e.droppedByPlayer.size() > 32) {
						g_e.droppedByPlayer.erase(g_e.droppedByPlayer.begin());
					}
				}
			}
			if (menu || !(player ? g_set.enhanced.load() : g_set.followerWeapons && a->IsPlayerTeammate())) {
				return RE::BSEventNotifyControl::kContinue;
			}
			const bool held = a->GetEquippedObject(false) == base || a->GetEquippedObject(true) == base;
			const bool inLeft = held && a->GetEquippedObject(false) != base;
			Lost       l{ ref, e->baseObj, e->oldContainer, now, false, inLeft };
			{
				std::scoped_lock lk(g_lock);
				if (held || std::ranges::any_of(g_e.unequips, [&](const Unequip& u) { return u.actor == l.actor && u.base == l.base && now - u.when < 1s; })) {
					Confirm(l);
				} else {
					Remember(g_e.waiting, l);
				}
			}
			StartTicker();
			return RE::BSEventNotifyControl::kContinue;
		}
	} g_containerSink;

	class MenuSink : public RE::BSTEventSink<RE::MenuOpenCloseEvent>
	{
	public:
		RE::BSEventNotifyControl ProcessEvent(const RE::MenuOpenCloseEvent* e, RE::BSTEventSource<RE::MenuOpenCloseEvent>*) override
		{
			if (e && !e->opening && IsItemMenu(e->menuName)) {
				{
					std::scoped_lock lk(g_lock);
					g_e.menuClosed = Clock::now();
					g_e.ours = false;  // whatever is in the hands now was picked in the menu
				}
				MarkHistory();
			}
			return RE::BSEventNotifyControl::kContinue;
		}
	} g_menuSink;

	// ---------------------------------------------------------------- swapping
	void UnequipHand(RE::PlayerCharacter* p, bool a_left)
	{
		auto* em = RE::ActorEquipManager::GetSingleton();
		auto* dom = RE::BGSDefaultObjectManager::GetSingleton();
		auto* form = p->GetEquippedObject(a_left);
		if (!em || !dom || !HandReadied(form)) {
			return;
		}
		if (form->Is(RE::FormType::Spell)) {
			p->DeselectSpell(form->As<RE::SpellItem>());
			return;
		}
		auto* obj = form->As<RE::TESBoundObject>();
		if (!obj) {
			return;
		}
		RE::ExtraDataList* worn = nullptr;
		if (auto* entry = p->GetEquippedEntryData(a_left); entry && entry->extraLists) {
			for (auto* xl : *entry->extraLists) {
				if (xl && xl->HasType(a_left && !IsShield(form) ? RE::ExtraDataType::kWornLeft : RE::ExtraDataType::kWorn)) {
					worn = xl;
					break;
				}
			}
		}
		auto* slot = dom->GetObject<RE::BGSEquipSlot>(a_left ? RE::DEFAULT_OBJECT::kLeftHandEquip : RE::DEFAULT_OBJECT::kRightHandEquip);
		em->UnequipObject(p, obj, worn, 1, IsShield(form) ? nullptr : slot, false, false, false, true);
	}

	bool Present(RE::PlayerCharacter* p, RE::TESObjectREFR::InventoryItemMap& a_inv, RE::FormID a_id)
	{
		auto* f = a_id ? RE::TESForm::LookupByID(a_id) : nullptr;
		if (!f) {
			return false;
		}
		if (f->Is(RE::FormType::Spell)) {
			return p->HasSpell(f->As<RE::SpellItem>());
		}
		auto* obj = f->As<RE::TESBoundObject>();
		return obj && (Entry(a_inv, obj) || CanFetch(p, a_id));
	}

	// the newest set of this kind whose weapon is there (or can be fetched); none of them: the newest one that has a
	// replacement of the same type
	// a_log (version 8): every set of the kind with the reason it was taken or not
	bool FindSet(RE::PlayerCharacter* p, RE::TESObjectREFR::InventoryItemMap& a_inv, Kind a_kind, Loadout& a_out, std::string* a_log = nullptr)
	{
		const auto note = [a_log](const std::string& t) {
			if (a_log) {
				*a_log += (a_log->empty() ? "" : "; ") + t;
			}
		};
		std::vector<Sets::Set> sets;
		{
			std::scoped_lock lk(g_lock);
			sets = g_e.sets;
		}
		for (const auto& s : sets) {
			if (s.kind != a_kind) {
				continue;
			}
			if (Present(p, a_inv, MainOf(s.l))) {
				a_out = s.l;
				note(SetText(s.l) + (Carried(p, a_inv, MainOf(s.l)) ? " = ready" : " = knocked away, can be fetched"));
				return true;
			}
			note(SetText(s.l) + " = no, " + NameOf(RE::TESForm::LookupByID(MainOf(s.l))) + " is not carried (or known) any more");
		}
		for (const auto& s : sets) {
			auto* main = RE::TESForm::LookupByID(MainOf(s.l));
			auto* rep = s.kind == a_kind && main && main->Is(RE::FormType::Weapon) ? Replacement(a_inv, main) : nullptr;
			if (rep) {
				a_out = s.l;
				note("instead of " + NameOf(main) + ": " + NameOf(rep));
				return true;
			}
		}
		if (a_log && a_log->empty()) {
			*a_log = "none used yet";
		}
		return false;
	}

	// equips a set as the current loadout. Drawing is done by the caller or the draw watch
	void SwapTo(RE::PlayerCharacter* p, const Loadout& a_set, const std::string& a_label, bool a_retry = false, const std::string& a_say = {})
	{
		{
			std::scoped_lock lk(g_lock);
			const auto       ammo = g_loadout.ammo;
			g_loadout = a_set;
			if (!g_loadout.ammo) {
				g_loadout.ammo = ammo;  // as Snapshot does: the last arrows stay known
			}
			g_quietUntil = Clock::now() + 2s;
		}
		OurEquip();
		const auto       asked = EquipLoadout(p, a_set, false, true, a_label, a_say);
		std::scoped_lock lk(g_lock);
		g_e.cursor = a_set;
		g_e.cursorValid = true;
		g_e.check = { asked.right.form || asked.left.form, false, a_retry, Clock::now() + 1500ms, a_set, asked, a_label };
	}

	// the last loadout again (its weapon fetched when it was knocked away); its weapon gone: the next older set of that kind
	bool RestoreLast(RE::PlayerCharacter* p)
	{
		Loadout l;
		{
			std::scoped_lock lk(g_lock);
			l = g_loadout;
		}
		const auto kind = KindOf(l);
		if (kind == Kind::kNone) {
			return false;
		}
		if (kind != Kind::kRanged) {
			l.ammo = 0;
		}
		PickUpLoadout(p, l);  // near by on the ground, too
		auto inv = p->GetInventory();
		if (!Present(p, inv, MainOf(l)) && !FindSet(p, inv, kind, l)) {
			return false;
		}
		SwapTo(p, l, "Rearmed");
		return true;
	}

	void SayStays(const std::string& a_msg)
	{
		{
			std::scoped_lock lk(g_lock);
			if (Clock::now() - g_e.stayNotice < 4s) {
				return;
			}
			g_e.stayNotice = Clock::now();
		}
		if (g_set.notify) {
			RE::SendHUDMessage::ShowHUDMessage(a_msg.c_str(), nullptr, false);
		}
	}

	// version 8: one set after the other. Our own switches do not change the order, so it stays the same all the way round
	void CycleSets(RE::PlayerCharacter* p, int a_taps)
	{
		std::vector<Sets::Set> sets;
		Loadout                cursor;
		bool                   cursorValid = false;
		int                    gap = -1;
		{
			std::scoped_lock lk(g_lock);
			gap = g_e.gap;
			sets = g_e.sets;
			cursor = g_e.cursor;
			cursorValid = g_e.cursorValid;
		}
		auto*             right = p->GetEquippedObject(false);
		auto*             left = p->GetEquippedObject(true);
		auto              inv = p->GetInventory();
		std::vector<bool> usable;
		std::string       seen;
		int               now = -1;
		for (std::size_t i = 0; i < sets.size(); ++i) {
			const auto& l = sets[i].l;
			const auto  main = MainOf(l);
			usable.push_back(Present(p, inv, main));
			const bool here = cursorValid ? Sets::Same(l, cursor) :
			                                Sets::HandsMatch(l.right.form, l.left.form, TwoHanded(RE::TESForm::LookupByID(l.right.form)), right ? right->GetFormID() : 0,
			                                    left ? left->GetFormID() : 0, HandReadied(right), HandReadied(left));
			if (here && now < 0) {
				now = static_cast<int>(i);
			}
			seen += std::format("{}{}: {} = {}{}", i ? "; " : "", i + 1, SetText(l),
				!usable.back() ? "no, " + NameOf(RE::TESForm::LookupByID(main)) + " is not carried (or known) any more" :
				Carried(p, inv, main)  ? "ready" :
                                         "knocked away, can be fetched",
				now == static_cast<int>(i) ? " (here)" : "");
		}
		const int to = now < 0 && gap >= 0 ? Sets::NextFromGap(usable, gap, a_taps) : Sets::NextSet(usable, now, a_taps);
		logger::info("switch: {} tap(s) from {} / {}. {}", a_taps, NameOf(right), NameOf(left), seen);
		if (to < 0) {
			const bool others = std::ranges::count(usable, true) > (now >= 0 && usable[static_cast<std::size_t>(now)] ? 1 : 0);
			logger::info("switch: stays, {}", others ? "that many taps lead back to where it was" : "no other set to go to");
			if (!others) {
				SayStays("Rearm: no other weapon set to switch to");
			}
			return;
		}
		const auto label = std::format("{} of {}", to + 1, sets.size());
		logger::info("switch: to set {}: {}", label, SetText(sets[static_cast<std::size_t>(to)].l));
		SwapTo(p, sets[static_cast<std::size_t>(to)].l, label);
	}

	void DoCycle(RE::PlayerCharacter* p, int a_taps)
	{
		SettleHistory(p);  // a weapon picked a moment ago is remembered before it is swapped away
		if (LostFromLoadout(p)) {
			logger::info("tap: the weapon that was knocked away first");
			RestoreLast(p);
			return;
		}
		bool    leftover = false;
		Loadout next;
		{
			std::scoped_lock lk(g_lock);
			leftover = g_e.leftover;
			next = g_loadout;
			g_e.leftover = false;
		}
		if (leftover) {
			auto inv = p->GetInventory();
			if (Present(p, inv, MainOf(next)) && next.any()) {
				logger::info("switch: a weapon broke before, so to the newest set that is left: {}", SetText(next));
				SwapTo(p, next, "Rearmed");
				return;
			}
		}
		if (g_set.switchMode == 1) {
			CycleSets(p, a_taps);
			return;
		}
		const auto                      now = KindOf(p->GetEquippedObject(false), p->GetEquippedObject(true));
		auto                            inv = p->GetInventory();
		std::array<Loadout, Sets::kKinds> found{};
		std::array<bool, Sets::kKinds>    available{};
		std::string                       seen;
		for (std::size_t k = 0; k < Sets::kKinds; ++k) {
			if (static_cast<Kind>(k) == now) {
				continue;
			}
			std::string why;
			available[k] = FindSet(p, inv, static_cast<Kind>(k), found[k], &why);
			seen += std::string(seen.empty() ? "" : " | ") + KindName(static_cast<Kind>(k)) + ": " + why;
		}
		const auto to = Sets::Next(now, available, a_taps);
		logger::info("switch: {} tap(s) from {} ({} / {}). {}", a_taps, KindName(now), NameOf(p->GetEquippedObject(false)), NameOf(p->GetEquippedObject(true)), seen);
		if (to == Kind::kNone) {
			const bool nothing = std::ranges::none_of(available, [](bool b) { return b; });
			bool       gap = false;
			{
				std::scoped_lock lk(g_lock);
				gap = g_e.gap >= 0;
			}
			Loadout same;
			if (nothing && gap && FindSet(p, inv, now, same)) {
				logger::info("switch: the set in the hands was taken off the list, no other type: {}", SetText(same));
				SwapTo(p, same, KindName(now));
				return;
			}
			logger::info("switch: stays, {}", nothing ? "no other type of weapon or magic to go to" : "that many taps lead back to where it was");
			if (nothing) {
				SayStays(std::string("Rearm: nothing to switch to. Equip a ") +
						 (now == Kind::kMelee ? "bow or spell" : now == Kind::kRanged ? "melee weapon or spell" : "melee weapon or bow") + " once");
			}
			return;
		}
		logger::info("switch: {} -> {}: {}", KindName(now), KindName(to), SetText(found[static_cast<std::size_t>(to)]));
		SwapTo(p, found[static_cast<std::size_t>(to)], KindName(to));
	}

	// ---------------------------------------------------------------- version 10: a set off the list
	std::string SetNames(const Loadout& l)
	{
		std::string out;
		for (const auto id : { l.right.form, l.left.form }) {
			if (id) {
				out += (out.empty() ? "" : ", ") + NameOf(RE::TESForm::LookupByID(id));
			}
		}
		return out;
	}

	void Say(const std::string& a_msg)
	{
		if (g_set.notify) {
			RE::SendHUDMessage::ShowHUDMessage(a_msg.c_str(), nullptr, false);
		}
	}

	// main thread. a_set: one of the list (F1 page); nullptr: the one in the hands
	void RemoveSet(RE::PlayerCharacter* p, const Loadout* a_set)
	{
		SettleHistory(p);  // a weapon equipped a moment ago is in the list before it is taken off
		const auto  hands = HandsSet(p);
		auto*       right = p->GetEquippedObject(false);
		auto*       left = p->GetEquippedObject(true);
		std::string say;
		{
			std::scoped_lock lk(g_lock);
			const int        here = hands.kind == Kind::kNone ? -1 : Sets::InHands(g_e.sets, hands.l, g_e.cursorValid ? &g_e.cursor : nullptr);
			int              at = here;
			if (a_set) {
				const auto x = std::ranges::find_if(g_e.sets, [&](const Sets::Set& y) { return Sets::Same(y.l, *a_set); });
				at = x == g_e.sets.end() ? -1 : static_cast<int>(x - g_e.sets.begin());
			}
			if (at < 0) {
				say = !a_set && HandsEmpty(p) ? "Nothing in your hands, nothing removed" : "Not in the list";
				logger::info("remove: {} / {}: {}", NameOf(right), NameOf(left), say);
			} else {
				const auto gone = g_e.sets[static_cast<std::size_t>(at)].l;
				Sets::Remove(g_e.sets, at, at == here, g_e.gap);
				Sets::Bar(g_e.barred, gone);
				if (at == here) {
					g_e.cursorValid = false;
					// the hands as they are now, should this weapon break
					g_e.handRight = right ? right->GetFormID() : 0;
					g_e.handLeft = left ? left->GetFormID() : 0;
				}
				if (g_e.check.active && Sets::Same(g_e.check.set, gone)) {
					g_e.check.active = false;  // its second try would equip it again
				}
				// empty hands + the key: the newest set that is left
				auto last = g_loadout;
				if (TwoHanded(RE::TESForm::LookupByID(last.right.form))) {
					last.left = {};
				}
				if (Sets::SameItems(last, gone)) {
					const auto ammo = g_loadout.ammo;
					g_loadout = g_e.sets.empty() ? Loadout{} : g_e.sets.front().l;
					if (!g_loadout.ammo) {
						g_loadout.ammo = ammo;
					}
					g_e.leftover = g_e.leftover && !g_e.sets.empty();
				}
				say = std::format("Removed from the list: {} ({} left)", SetNames(gone), g_e.sets.size());
				logger::info("remove: {} (was {}, {}), {} left; empty hands now bring {}", SetText(gone), at + 1, at == here ? "in the hands" : "not in the hands",
					g_e.sets.size(), SetText(g_loadout));
			}
		}
		Say(say);
	}

	// the remove key counts as held while its events keep coming (one with every frame): a release that got lost in a menu or
	// behind another window cannot leave it stuck
	std::atomic<std::int64_t> g_removeSeen{ 0 };  // milliseconds; 0 = up
	std::int64_t Millis() { return std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now().time_since_epoch()).count(); }
	void SeeRemoveKey(const RE::ButtonEvent* b)
	{
		if (g_removeKey.own && b->GetDevice() == g_removeKey.device && b->GetIDCode() == g_removeKey.code) {
			g_removeSeen = b->IsUp() ? 0 : Millis();
		}
	}
	bool RemoveKeyHeld() { return g_removeSeen && Millis() - g_removeSeen < 500; }

	// ---------------------------------------------------------------- the press
	Press DecidePress(RE::PlayerCharacter* p)
	{
		const auto now = Clock::now();
		{
			std::scoped_lock lk(g_lock);
			if (g_e.press.valid && now - g_e.press.when < 100ms) {
				return g_e.press;  // the other one of the two has seen this press already
			}
		}
		Press       r;
		const char* why = "";
		const auto  attack = p->AsActorState()->GetAttackState();
		const bool  aiming = attack >= RE::ATTACK_STATE_ENUM::kBowDraw && attack <= RE::ATTACK_STATE_ENUM::kBowDrawn;  // the game's R lowers the bow
		r.valid = true;
		r.when = now;
		r.out = WeaponOut(p);
		r.empty = HandsEmpty(p);
		bool leftover = false;
		{
			std::scoped_lock lk(g_lock);
			leftover = g_e.leftover || g_e.broken.active;  // a weapon broke without a replacement (or is about to be replaced): this tap brings the next set, in and out of combat
		}
		r.remove = RemoveKeyHeld();
		// (the first that applies is what the log says)
		if (r.remove) {
			r.takes = true;  // neither the game nor any rule below gets this press
		} else if (BeastForm()) {
			r.why = "beast form";
		} else if (r.empty && !leftover) {
			r.why = "empty hands";
		} else if (!CanRearmNow(p, &why)) {
			r.why = why;
		} else if (p->IsInKillMove()) {
			r.why = "in a kill move";
		} else if (!p->IsInCombat() && !g_set.switchOutside && !leftover) {
			r.why = "not in combat";
		} else if (!p->IsInCombat() && (ItemMenuOpen() || (!p->IsOnMount() && p->AsActorState()->GetSitSleepState() != RE::SIT_SLEEP_STATE::kNormal))) {
			r.why = "sitting, lying or in a menu";
		} else if (!r.out && !leftover) {
			r.why = "weapons are put away";
		} else if (aiming) {
			r.why = "bow drawn back, R lowers it";
		} else {
			r.takes = true;
		}
		std::scoped_lock lk(g_lock);
		g_e.press = r;
		return r;
	}

	// the game's Ready Weapon handler draws or sheathes on the press: it does not get the presses Enhanced Mode uses
	struct ReadyWeaponHook
	{
		static void thunk(RE::ReadyWeaponHandler* a_this, RE::ButtonEvent* a_event, RE::PlayerControlsData* a_data)
		{
			if (g_set.enhanced && !g_key.own && a_event && a_event->IsDown()) {
				if (auto* p = RE::PlayerCharacter::GetSingleton(); p && DecidePress(p).takes) {
					return;
				}
			}
			func(a_this, a_event, a_data);
		}
		static inline REL::Relocation<decltype(thunk)> func;

		static void Install()
		{
			// ProcessButton moved two places down in 1.7.99 (CommonLibSSE NG PlayerInputHandler.h)
			const std::size_t                     index = REL::Module::IsAtLeast(SKSE::RUNTIME_SSE_1_7_99) ? 6 : 4;
			REL::Relocation<std::uintptr_t> vtbl{ RE::VTABLE_ReadyWeaponHandler[0] };
			func = vtbl.write_vfunc(index, thunk);
			logger::info("Ready Weapon handler hooked (function {})", index);
		}
	};

	// the key in Enhanced Mode. false: the rules of version 6 go for this event
	bool EnhancedKey(RE::PlayerCharacter* p, const RE::ButtonEvent* b)
	{
		static bool  ours = false;  // this press belongs to Enhanced Mode (input events come one after the other)
		static bool  done = false;  // the hold was used
		static Press press;
		if (b->IsDown()) {
			press = DecidePress(p);
			done = false;
			if (press.remove) {
				ours = done = true;  // no switch, no hold, nothing on the release
				{
					std::scoped_lock lk(g_lock);
					g_e.taps = g_e.cycle = 0;
				}
				const char* why = "";
				const bool  can = CanRearmNow(p, &why) && !BeastForm();
				logger::info("{} held and the key pressed: {}", g_removeKey.name, can ? std::string("the set in the hands off the list") : std::string("not now ") + (*why ? why : "(beast form)"));
				if (can) {
					SKSE::GetTaskInterface()->AddTask([] {
						if (auto* pc = RE::PlayerCharacter::GetSingleton()) {
							RemoveSet(pc, nullptr);
						}
					});
				}
				return true;
			}
			// looking up (the bow at once) and empty hands work as in version 6
			const bool instant = !g_set.instantOnlyInCombat || p->IsInCombat();
			bool       up = instant && !BowInHand(p) && LookUpDegrees(p) >= g_set.lookUpDegrees;
			if (up) {
				auto inv = p->GetInventory();
				up = BestBow(inv) != nullptr;
			}
			ours = !BeastForm() && (!press.empty || press.takes) && !up;
			logger::info("R pressed: combat {}, weapon state {}, attack state {}, right {}, left {}: {}", p->IsInCombat() ? "yes" : "no",
				static_cast<std::uint32_t>(p->AsActorState()->GetWeaponState()), static_cast<std::uint32_t>(p->AsActorState()->GetAttackState()),
				NameOf(p->GetEquippedObject(false)), NameOf(p->GetEquippedObject(true)),
				up ? std::string("looking up, the bow") : press.takes ? std::string("a tap for Enhanced Mode") : "the normal R (" + press.why + ")");
			std::scoped_lock lk(g_lock);
			g_e.drawWatch = false;
			// a second tap in the making: decided on the release. Not for ever: the release can get lost in a menu
			g_e.tapsUntil = Clock::now() + Ms(g_set.sheatheSeconds + 0.5f);
			if (!ours || !press.takes) {
				g_e.taps = 0;
				g_e.cycle = 0;  // a switch still waiting for free hands would undo what this press does
			}
			return ours;
		}
		if (b->IsUp()) {
			bool tapped = false;
			{
				std::scoped_lock lk(g_lock);
				g_e.press.valid = false;
				if (ours && !done && press.takes) {
					++g_e.taps;
					g_e.tapsUntil = Clock::now() + Ms(g_set.doubleTapSeconds);
					tapped = true;
				} else {
					g_e.taps = 0;
				}
			}
			if (tapped) {
				StartTicker();
			} else if (ours && !done && g_key.own && !press.out && (p->IsInCombat() || g_set.switchOutside)) {
				const char* why = "";
				if (CanRearmNow(p, &why)) {
					p->DrawWeaponMagicHands(true);  // the game does nothing on an own hotkey
				}
			}
			return ours;
		}
		if (ours && !done && b->IsHeld() && b->HeldDuration() >= g_set.sheatheSeconds) {
			done = true;
			{
				std::scoped_lock lk(g_lock);
				g_e.taps = 0;
				g_e.cycle = 0;
			}
			const char* why = "";
			if (!CanRearmNow(p, &why)) {
				logger::info("key held {:.1f} s: not now ({})", b->HeldDuration(), why);
			} else if (LostFromLoadout(p)) {
				logger::info("key held {:.1f} s: the weapon that was knocked away", b->HeldDuration());
				if (RestoreLast(p) && g_set.drawAfter) {
					p->DrawWeaponMagicHands(true);
				}
			} else if (press.out && WeaponOut(p)) {
				logger::info("key held {:.1f} s: weapons away", b->HeldDuration());
				p->DrawWeaponMagicHands(false);
			}
		}
		return ours;
	}

	// ---------------------------------------------------------------- followers
	void GiveBack()
	{
		std::vector<Lost> all;
		const auto        now = Clock::now();
		{
			std::scoped_lock lk(g_lock);
			all = g_e.followers;
		}
		for (const auto& l : all) {
			if (now - l.when < 3s) {
				continue;
			}
			auto* a = RE::TESForm::LookupByID<RE::Actor>(l.actor);
			auto* obj = RE::TESForm::LookupByID<RE::TESBoundObject>(l.base);
			bool  gone = false;
			auto* r = a && obj ? LostRef(l, a, gone) : nullptr;
			if (!r || a->IsDead() || !a->IsPlayerTeammate() || !g_set.followerWeapons || now - l.when > 60s) {
				logger::info("{} not given back to {}: {}", NameOf(obj), a ? a->GetName() : "?", r ? "dead, no follower any more or too long ago" : "no longer there");
			} else if (!a->Is3DLoaded() || a->IsInRagdollState() || a->AsActorState()->GetKnockState() != RE::KNOCK_STATE_ENUM::kNormal ||
					   a->AsActorState()->IsBleedingOut() || a->IsInKillMove() || (g_ostimSceneFaction && a->IsInFaction(g_ostimSceneFaction))) {
				continue;  // later
			} else {
				RE::NiPointer<RE::TESObjectREFR> keep(r);
				Hand                             h{ l.base };
				if (auto* e = r->extraList.GetByType<RE::ExtraEnchantment>(); e && e->enchantment) {
					h.enchant = e->enchantment->GetFormID();
				}
				if (auto* hp = r->extraList.GetByType<RE::ExtraHealth>()) {
					h.health = hp->health;
				}
				const auto before = CountOf(a, obj);
				a->PickUpObject(r, 1, false, false);
				auto* em = RE::ActorEquipManager::GetSingleton();
				auto* dom = RE::BGSDefaultObjectManager::GetSingleton();
				if (CountOf(a, obj) > before && em && dom) {
					auto  inv = a->GetInventory();
					auto* slot = IsShield(obj) ? nullptr : dom->GetObject<RE::BGSEquipSlot>(l.left ? RE::DEFAULT_OBJECT::kLeftHandEquip : RE::DEFAULT_OBJECT::kRightHandEquip);
					em->EquipObject(a, obj, BestCopy(Entry(inv, obj), h, before > 0), 1, slot, false, false, true, true);
					const std::string msg = std::string(a->GetDisplayFullName()) + " has " + NameOf(obj) + " back";
					logger::info("{}", msg);
					if (g_set.notify) {
						RE::SendHUDMessage::ShowHUDMessage(msg.c_str(), nullptr, false);
					}
				} else {
					logger::info("{} could not be given back to {}", NameOf(obj), a->GetName());
				}
			}
			std::scoped_lock lk(g_lock);
			std::erase_if(g_e.followers, [&](const Lost& x) { return x.ref == l.ref; });
		}
	}

	// ---------------------------------------------------------------- what has to wait a moment
	std::atomic<bool> g_ticking{ false };
	std::atomic<std::uint32_t> g_tickRun{ 0 };  // a newer clock ends an older one that has not noticed its end yet
	std::atomic<bool> g_tickQueued{ false };

	// ---------------------------------------------------------------- a weapon that broke (version 9)
	Sets::Type TypeOf(const RE::TESForm* f)
	{
		auto* w = f ? f->As<RE::TESObjectWEAP>() : nullptr;
		if (!w) {
			return Sets::Type::kOther;
		}
		switch (w->GetWeaponType()) {
		case RE::WEAPON_TYPE::kOneHandSword:
			return Sets::Type::kSword;
		case RE::WEAPON_TYPE::kOneHandDagger:
			return Sets::Type::kDagger;
		case RE::WEAPON_TYPE::kOneHandAxe:
			return Sets::Type::kAxe;
		case RE::WEAPON_TYPE::kOneHandMace:
			return Sets::Type::kMace;
		case RE::WEAPON_TYPE::kTwoHandSword:
			return Sets::Type::kGreatsword;
		case RE::WEAPON_TYPE::kTwoHandAxe:  // the game has one type for both: the keyword tells
			return w->HasKeywordString("WeapTypeWarhammer") ? Sets::Type::kWarhammer : Sets::Type::kBattleaxe;
		case RE::WEAPON_TYPE::kBow:
			return Sets::Type::kBow;
		case RE::WEAPON_TYPE::kCrossbow:
			return Sets::Type::kCrossbow;
		default:
			return Sets::Type::kOther;
		}
	}

	RE::TESAmmo* BestAmmo(RE::TESObjectREFR::InventoryItemMap& a_inv, bool a_bolts)
	{
		if (!a_bolts) {
			return BestArrows(a_inv);
		}
		RE::TESAmmo* best = nullptr;
		for (auto& [obj, data] : a_inv) {
			auto* am = obj ? obj->As<RE::TESAmmo>() : nullptr;
			if (am && data.first > 0 && am->GetPlayable() && am->IsBolt() && !ExcludedArrow(am) &&
				(!best || am->GetRuntimeData().data.damage > best->GetRuntimeData().data.damage)) {
				best = am;
			}
		}
		return best;
	}

	void DropBroken(const std::string& a_why)
	{
		std::scoped_lock lk(g_lock);
		g_e.broken.active = false;
		logger::info("replacing: not done, {}", a_why);
	}

	void ReplaceBroken(RE::PlayerCharacter* p, RE::WEAPON_STATE a_state)
	{
		Broken      b;
		bool        exchanged = false;
		const auto  now = Clock::now();
		std::vector<RE::FormID> left;
		auto*       right = p->GetEquippedObject(false);
		auto*       other = p->GetEquippedObject(true);
		{
			std::scoped_lock lk(g_lock);
			b = g_e.broken;
			if (!b.active || now < b.at) {
				return;
			}
			for (const auto& m : g_e.removed) {
				if (m.when > b.at - 800ms) {
					left.push_back(m.base);
				}
			}
			for (auto* f : { right, other }) {
				exchanged = exchanged || (f && std::ranges::any_of(g_e.added, [&](const Moved& m) { return m.base == f->GetFormID() && m.when > b.at - 800ms; }));
			}
		}
		const char* why = "";
		auto*       ui = RE::UI::GetSingleton();
		if (p->IsDead() || BeastForm()) {
			return DropBroken("dead or in beast form");
		}
		if (Sets::Stripped(left, b.forms)) {
			return DropBroken(std::format("{} items left the bags at once: a script is taking your gear, nothing broke", left.size()));
		}
		if (exchanged) {
			return DropBroken("a script gave you another weapon for it");
		}
		if (ItemMenuOpen() || (ui && ui->IsMenuOpen(RE::DialogueMenu::MENU_NAME)) || (g_ostimSceneFaction && p->IsInFaction(g_ostimSceneFaction))) {
			return DropBroken("menu, dialogue or OStim scene");
		}
		if (!CanRearmNow(p, &why) || p->IsInKillMove() || p->IsInRagdollState() || p->AsActorState()->IsBleedingOut()) {
			if (now > b.giveUp) {
				DropBroken(std::string("not possible for 6 s ") + why);
			}
			return;  // controls off or a kill move: a moment later
		}
		const bool busy = (a_state != RE::WEAPON_STATE::kDrawn && a_state != RE::WEAPON_STATE::kSheathed) || p->AsActorState()->GetAttackState() != RE::ATTACK_STATE_ENUM::kNone;
		if (busy && now < b.busyUntil) {
			return;
		}
		{
			std::scoped_lock lk(g_lock);
			g_e.broken.active = false;
		}

		auto                         inv = p->GetInventory();
		std::vector<Sets::Candidate> bags;
		std::string                  seen;
		for (auto& [obj, data] : inv) {
			auto* w = obj ? obj->As<RE::TESObjectWEAP>() : nullptr;
			const auto type = TypeOf(w);
			if (!w || data.first <= 0 || type == Sets::Type::kOther || !w->GetPlayable() || w->IsBound()) {
				continue;
			}
			// the number the inventory shows: tempering, skill and perks are in it, the enchantment is not
			const float damage = data.second ? p->GetDamage(data.second.get()) : static_cast<float>(w->GetAttackDamage());
			bags.push_back({ w->GetFormID(), type, damage, data.first, !Sets::Shoots(type) || BestAmmo(inv, type == Sets::Type::kCrossbow) != nullptr });
			seen += std::format("{}{} {:.0f}{}", seen.empty() ? "" : ", ", NameOf(w), damage, data.first > 1 ? std::format(" x{}", data.first) : "");
		}
		// what the sets still have (Present takes g_lock itself, so it cannot be asked under it)
		std::vector<Sets::Set> sets;
		{
			std::scoped_lock lk(g_lock);
			sets = g_e.sets;
		}
		std::vector<RE::FormID> there;
		for (const auto& x : sets) {
			if (Present(p, inv, MainOf(x.l))) {
				there.push_back(MainOf(x.l));
			}
		}
		const auto usable = [&](const Sets::Set& x) { return std::ranges::find(there, MainOf(x.l)) != there.end(); };
		logger::info("replacing: you carry {}", seen.empty() ? "no other weapon" : seen);

		Loadout     want = b.was;
		std::string say;
		bool        done = false;
		for (const auto id : b.forms) {
			auto* f = RE::TESForm::LookupByID(id);
			if (!f) {
				continue;
			}
			// the hand it was in; two of the same: the one that does not have it any more
			bool inLeft = want.left.form == id && want.right.form != id;
			if (want.left.form == id && want.right.form == id) {
				inLeft = right && right->GetFormID() == id;
			} else if (!inLeft && want.right.form != id) {
				continue;  // this hand has been taken care of
			}
			auto& hand = inLeft ? want.left : want.right;
			if (!IsShield(f) && CountOf(p, f->As<RE::TESBoundObject>()) > 0 && ((right && right->GetFormID() == id && !inLeft) || (other && other->GetFormID() == id && inLeft))) {
				logger::info("replacing: {} is still in the hand (one of several)", NameOf(f));
				continue;
			}
			if (IsShield(f)) {
				auto* rep = Replacement(inv, f);
				hand = { rep ? rep->GetFormID() : 0 };
				say += (say.empty() ? "" : "; ") + NameOf(f) + " broke: " + (rep ? NameOf(rep) + " equipped" : "no other shield");
				logger::info("replacing: {} -> {} (left hand, best shield)", NameOf(f), NameOf(rep));
				done = done || rep;
				continue;
			}
			const auto  type = TypeOf(f);
			const auto  keeps = inLeft ? want.right.form : want.left.form;
			std::size_t at = 0;
			auto        pick = Sets::Replace(bags, type, id, keeps, inLeft, false, at);
			if (pick == Sets::Pick::kNone && Sets::Shoots(type)) {
				// no melee weapon instead: the set is forgotten, and the next tap takes the newest set that is left
				std::scoped_lock lk(g_lock);
				const auto       n = Sets::Forget(g_e.sets, Kind::kRanged, usable);
				logger::info("replacing: {}: no other bow or crossbow (with ammunition), {} set(s) forgotten", NameOf(f), n);
				const bool dry = std::ranges::any_of(bags, [](const Sets::Candidate& x) { return Sets::Shoots(x.type); });
				say = NameOf(f) + " broke: " + (dry ? "nothing to shoot with the other one" : type == Sets::Type::kCrossbow ? "no other crossbow" : "no other bow");
				hand = {};
				continue;
			}
			if (pick == Sets::Pick::kNone) {
				pick = Sets::Replace(bags, type, id, keeps, inLeft, true, at);
			}
			if (pick == Sets::Pick::kNone) {
				logger::info("replacing: {} ({} hand): nothing fits", NameOf(f), inLeft ? "left" : "right");
				say += (say.empty() ? "" : "; ") + NameOf(f) + " broke: nothing to replace it";
				hand = {};
				continue;
			}
			auto*                        rep = RE::TESForm::LookupByID(bags[at].form);
			static constexpr const char* reasons[] = { "", "another one of the same", "best of the same type", "best for as many hands", "best melee weapon" };
			logger::info("replacing: {} -> {}, damage {:.0f} ({} hand, {})", NameOf(f), NameOf(rep), bags[at].damage, inLeft ? "left" : "right", reasons[static_cast<int>(pick)]);
			hand = { bags[at].form };
			if (auto* entry = Entry(inv, rep->As<RE::TESBoundObject>()); entry && entry->extraLists) {  // the best tempered copy
				hand.health = 1.0f;
				for (auto* xl : *entry->extraLists) {
					auto* hp = xl ? xl->GetByType<RE::ExtraHealth>() : nullptr;
					if (hp && hp->health > hand.health) {
						hand.health = hp->health;
						auto* en = xl->GetByType<RE::ExtraEnchantment>();
						hand.enchant = en && en->enchantment ? en->enchantment->GetFormID() : 0;
					}
				}
			}
			if (Sets::Shoots(bags[at].type)) {
				const bool bolts = bags[at].type == Sets::Type::kCrossbow;
				auto*      ammo = p->GetCurrentAmmo();
				if (!ammo || ammo->IsBolt() != bolts || !Entry(inv, ammo)) {
					ammo = BestAmmo(inv, bolts);
				}
				want.ammo = ammo ? ammo->GetFormID() : 0;
			}
			say += (say.empty() ? "" : "; ") + NameOf(f) + " broke: " + NameOf(rep) + " equipped";
			done = true;
		}
		if (say.empty()) {
			return;
		}
		if (KindOf(want) != Kind::kRanged) {
			want.ammo = 0;
		}
		if (!done) {
			// The other hand may have kept its weapon: that is a set as any other. Otherwise whatever Skyrim puts in the hand now
			// was not chosen, and the next tap goes straight to the newest set that is left
			std::scoped_lock lk(g_lock);
			if (KindOf(want) != Kind::kNone) {
				Sets::ReplaceSet(g_e.sets, b.was, { want, KindOf(want) });
				want.ammo = g_loadout.ammo;
				g_loadout = want;
			} else {
				const auto next = std::ranges::find_if(g_e.sets, [&](const Sets::Set& x) {
					auto* bow = x.kind == Kind::kRanged ? RE::TESForm::LookupByID(MainOf(x.l)) : nullptr;
					return usable(x) && (!bow || BestAmmo(inv, TypeOf(bow) == Sets::Type::kCrossbow));
				});
				g_e.leftover = next != g_e.sets.end();
				g_e.cursorValid = false;
				if (g_e.leftover) {
					const auto ammo = g_loadout.ammo;
					g_loadout = next->l;
					if (!g_loadout.ammo) {
						g_loadout.ammo = ammo;
					}
				}
				logger::info("replacing: the next tap of R takes {}", g_e.leftover ? SetText(g_loadout) : "what it finds, no other set is left");
			}
			if (g_set.notify) {
				RE::SendHUDMessage::ShowHUDMessage(say.c_str(), nullptr, false);
			}
			return;
		}
		{
			std::scoped_lock lk(g_lock);
			if (Sets::IsBarred(g_e.barred, want)) {
				std::erase_if(g_e.sets, [&](const Sets::Set& x) { return Sets::SameItems(x.l, b.was); });
				logger::info("replacing: {} was taken off the list: stays off", SetText(want));
			} else if (!Sets::ReplaceSet(g_e.sets, b.was, { want, KindOf(want) })) {
				Sets::Push(g_e.sets, { want, KindOf(want) }, [&](const Sets::Set& x) { return Carried(p, inv, MainOf(x.l)); });
			}
			g_e.taps = g_e.cycle = 0;  // a tap in that moment asked for a weapon, not for the next one
			g_goneAt = {};  // from here on the hands are Rearm's, and then the player's again
		}
		SwapTo(p, want, "Replaced", false, say);  // (clears the leftover mark)
		if (b.out) {
			std::scoped_lock lk(g_lock);
			g_e.drawWatch = true;
			g_e.drawFrom = Clock::now() + 150ms;
			g_e.drawUntil = Clock::now() + 2500ms;
		}
	}

	// version 8: is what the switch wanted really in the hands? Not: once more, then a notice
	void CheckHands(RE::PlayerCharacter* p, RE::WEAPON_STATE a_state)
	{
		Check c;
		{
			std::scoped_lock lk(g_lock);
			c = g_e.check;
		}
		if (!c.active) {
			return;
		}
		auto*      right = p->GetEquippedObject(false);
		auto*      left = p->GetEquippedObject(true);
		const bool match = Sets::HandsMatch(c.asked.right.form, c.asked.left.form, TwoHanded(RE::TESForm::LookupByID(c.asked.right.form)),
			right ? right->GetFormID() : 0, left ? left->GetFormID() : 0, HandReadied(right), HandReadied(left));
		if (Clock::now() < c.at) {
			if (match && !c.seen) {
				std::scoped_lock lk(g_lock);
				g_e.check.seen = true;
			}
			return;
		}
		{
			std::scoped_lock lk(g_lock);
			if (g_e.check.at != c.at) {
				return;  // a newer switch
			}
			g_e.check.active = false;
		}
		const auto got = NameOf(right) + " / " + NameOf(left);
		if (match) {
			logger::info("check: OK, {} in the hands{}", got, a_state == RE::WEAPON_STATE::kSheathed ? ", put away" : "");
			return;
		}
		if (c.seen) {  // it worked, and then somebody chose something else
			logger::info("check: it was right, then changed to {} (by you or another mod)", got);
			return;
		}
		const auto  want = NameOf(RE::TESForm::LookupByID(c.asked.right.form)) + " / " + NameOf(RE::TESForm::LookupByID(c.asked.left.form));
		const char* why = "";
		const bool  again = !c.retried && CanRearmNow(p, &why) && !p->IsInKillMove() && !BeastForm();
		logger::warn("check: FAILED, wanted {}, got {}{}", want, got, again ? ": once more" : c.retried ? " (second try)" : std::string(" (no second try: ") + why + ")");
		if (again) {
			SwapTo(p, c.set, c.label, true);
		} else if (g_set.notify) {
			const std::string msg = "Rearm: could not equip " + NameOf(RE::TESForm::LookupByID(MainOf(c.asked)));
			RE::SendHUDMessage::ShowHUDMessage(msg.c_str(), nullptr, false);
		}
	}

	// true: there is more to wait for
	bool Tick()
	{
		auto* p = RE::PlayerCharacter::GetSingleton();
		auto* ui = RE::UI::GetSingleton();
		if (!p || !ui || !p->Is3DLoaded()) {
			std::scoped_lock lk(g_lock);
			return g_e.history || !g_e.followers.empty();
		}
		const auto now = Clock::now();
		if (!ui->GameIsPaused()) {
			int  cycle = 0;
			bool watch = false;
			{
				std::scoped_lock lk(g_lock);
				if (g_e.taps && now >= g_e.tapsUntil) {
					g_e.cycle += g_e.taps;  // on top of taps still waiting for free hands
					g_e.cycleUntil = now + 1500ms;
					g_e.taps = 0;
				}
				cycle = g_e.cycle;
				watch = g_e.drawWatch && now >= g_e.drawFrom;
			}
			const auto st = p->AsActorState()->GetWeaponState();
			if (cycle) {
				const char* why = "";
				const bool  busy = (st != RE::WEAPON_STATE::kDrawn && st != RE::WEAPON_STATE::kSheathed) || p->AsActorState()->GetAttackState() != RE::ATTACK_STATE_ENUM::kNone;
				const bool  allowed = CanRearmNow(p, &why) && !BeastForm() && !p->IsInKillMove();
				bool        go = false;
				{
					std::scoped_lock lk(g_lock);
					go = allowed && !busy && g_e.cycle && !g_e.broken.active;
					if (go || (!allowed && !g_e.broken.active) || now >= g_e.cycleUntil) {
						if (!go) {
							logger::info("{} tap(s) dropped: {}", g_e.cycle, allowed ? "hands still busy (swing, draw) after 1.5 s" : *why ? why : "kill move or beast form");
						}
						g_e.cycle = 0;
					}
				}
				if (go) {
					DoCycle(p, cycle);
					std::scoped_lock lk(g_lock);
					g_e.drawWatch = true;
					g_e.drawFrom = now + 150ms;
					g_e.drawUntil = now + 2500ms;
				}
			} else if (watch) {
				const bool draw = st == RE::WEAPON_STATE::kSheathed && !HandsEmpty(p);  // (they were out when it began)
				{
					std::scoped_lock lk(g_lock);
					if (now >= g_e.drawUntil || (st == RE::WEAPON_STATE::kDrawn && now >= g_e.drawFrom + 1s)) {
						g_e.drawWatch = false;
					} else if (draw) {
						g_e.drawFrom = now + 300ms;
					}
				}
				if (draw) {
					p->DrawWeaponMagicHands(true);
				}
			}
			GiveBack();
			ReplaceBroken(p, st);
			CheckHands(p, st);
			bool hands = false;
			{
				std::scoped_lock lk(g_lock);
				hands = g_e.handsDue && now >= g_e.handsAt;
				g_e.handsDue = g_e.handsDue && !hands;
			}
			if (hands) {
				LogHands(p);
			}

			bool settled = false;
			{
				std::scoped_lock lk(g_lock);
				std::erase_if(g_e.waiting, [&](const Lost& l) { return now - l.when > 1s; });
				if (g_e.ours && !g_e.oursRead && now >= g_e.oursAt) {
					auto* right = p->GetEquippedObject(false);
					auto* left = p->GetEquippedObject(true);
					g_e.oursRight = right ? right->GetFormID() : 0;
					g_e.oursLeft = left ? left->GetFormID() : 0;
					g_e.oursRead = true;
				}
				// after an equip of ours the hands are watched for as long as Rearm ignores equips (g_quietUntil)
				settled = g_e.history && now >= g_e.historyAt && (!g_e.ours || now >= g_quietUntil);
			}
			if (settled) {
				SettleHistory(p);
			}
		}
		std::scoped_lock lk(g_lock);
		return g_e.taps || g_e.cycle || g_e.drawWatch || g_e.history || g_e.check.active || g_e.handsDue || g_e.broken.active || !g_e.waiting.empty() || !g_e.followers.empty();
	}

	// a small clock that only runs while something is waiting; the work itself is done in SKSE tasks
	void StartTicker()
	{
		if (g_ticking.exchange(true)) {
			return;
		}
		const auto run = ++g_tickRun;
		std::thread([run] {
			while (g_ticking && g_tickRun == run) {
				std::this_thread::sleep_for(std::chrono::milliseconds(30));
				if (g_tickQueued.exchange(true)) {
					continue;  // the last one has not run yet (loading screen)
				}
				SKSE::GetTaskInterface()->AddTask([] {
					g_tickQueued = false;
					if (!Tick()) {
						g_ticking = false;
						std::unique_lock lk(g_lock);
						const bool more = g_e.taps || g_e.cycle || g_e.history || g_e.check.active || g_e.handsDue || g_e.broken.active || !g_e.waiting.empty() || !g_e.followers.empty();
						lk.unlock();
						if (more) {
							StartTicker();  // something came in between
						}
					}
				});
			}
		}).detach();
	}

	// ---------------------------------------------------------------- Rearm.ini from the F1 page: only the value changes
	void WriteIni(const std::string& a_key, const std::string& a_value)
	{
		const auto  path = std::filesystem::current_path() / L"Data\\SKSE\\Plugins\\Rearm.ini";
		std::string text;
		{
			std::ifstream in(path, std::ios::binary);
			text.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
		}
		const std::string eol = text.find("\r\n") != std::string::npos || text.empty() ? "\r\n" : "\n";
		bool              found = false;
		for (std::size_t at = 0; at < text.size();) {
			auto end = text.find('\n', at);
			end = end == std::string::npos ? text.size() : end;
			auto stop = end > at && text[end - 1] == '\r' ? end - 1 : end;
			const auto eq = text.find('=', at);
			if (eq < stop) {
				auto name = text.substr(at, eq - at);
				std::erase_if(name, [](unsigned char c) { return std::isspace(c) != 0; });
				if (_stricmp(name.c_str(), a_key.c_str()) == 0) {
					text.replace(eq + 1, stop - eq - 1, a_value);
					found = true;
					break;
				}
			}
			at = end + 1;
		}
		if (!found) {
			if (text.empty()) {
				text = "[General]" + eol;
			} else if (text.back() != '\n') {
				text += eol;
			}
			text += a_key + "=" + a_value + eol;  // the file has one section
		}
		std::ofstream out(path, std::ios::binary | std::ios::trunc);
		out.write(text.data(), static_cast<std::streamsize>(text.size()));
		if (!out) {
			logger::error("could not write {}={} to Rearm.ini", a_key, a_value);
		} else {
			logger::info("F1: {}={}", a_key, a_value);
		}
	}

	void __stdcall RenderPage()
	{
		using namespace ImGuiMCP;
		auto check = [](const char* a_label, std::atomic<bool>& a_value, const char* a_key) {
			bool v = a_value;
			if (Checkbox(a_label, &v)) {
				a_value = v;
				WriteIni(a_key, v ? "1" : "0");
			}
		};
		auto slide = [](const char* a_label, std::atomic<float>& a_value, float a_min, float a_max, const char* a_format, const char* a_key) {
			float v = a_value;
			if (SliderFloat(a_label, &v, a_min, a_max, a_format)) {
				a_value = std::clamp(v, a_min, a_max);
			}
			if (IsItemDeactivatedAfterEdit()) {
				WriteIni(a_key, std::format("{:.2f}", a_value.load()));
			}
		};
		TextWrapped("Key: %s", g_key.own ? g_key.name.c_str() : "Ready Weapon (R). Another key: sHotkey in Rearm.ini");
		SeparatorText("Enhanced Mode");
		check("Enhanced Mode", g_set.enhanced, "bEnhancedMode");
		TextWrapped("Remembers your last 5 weapon sets. In combat with a weapon out a tap switches to another one. "
					"Double tap skips one. Hold = weapons away. Out of combat a tap works as in the normal game, unless you tick it below.");
		if (g_set.enhanced) {
			Text("A tap switches:");
			const int was = g_set.switchMode;
			int       mode = was;
			RadioButton("By type: melee, ranged, magic", &mode, 0);
			RadioButton("Through my last 5 sets, one after another", &mode, 1);
			if (mode != was) {
				g_set.switchMode = mode;
				WriteIni("iSwitchMode", std::to_string(mode));
			}
			check("Switch outside combat too", g_set.switchOutside, "bSwitchOutsideCombat");
			check("Replace a weapon that breaks in your hand, at once", g_set.replaceBroken, "bReplaceBroken");
			slide("Hold to put weapons away (seconds)", g_set.sheatheSeconds, 0.4f, 3.0f, "%.1f", "fSheatheSeconds");
			slide("Wait for a second tap (seconds)", g_set.doubleTapSeconds, 0.1f, 0.6f, "%.2f", "fDoubleTapSeconds");
			// what is in the hands is read on the main thread, twice a second while the page is open
			static std::atomic<std::int64_t> asked{ 0 };
			if (Millis() - asked > 500) {
				asked = Millis();
				SKSE::GetTaskInterface()->AddTask([] {
					if (auto* p = RE::PlayerCharacter::GetSingleton()) {
						const auto       hands = HandsSet(p);
						std::scoped_lock lk(g_lock);
						g_e.page = hands.l;
					}
				});
			}
			std::vector<Sets::Set> sets;
			int                    here = -1;
			{
				std::scoped_lock lk(g_lock);
				sets = g_e.sets;
				here = g_e.page.any() ? Sets::InHands(sets, g_e.page, g_e.cursorValid ? &g_e.cursor : nullptr) : -1;
			}
			Text("Remembered sets (newest first):");
			for (int i = 0; i < static_cast<int>(sets.size()); ++i) {
				const auto& x = sets[static_cast<std::size_t>(i)];
				PushID(i);
				if (SmallButton("Remove")) {
					SKSE::GetTaskInterface()->AddTask([set = x.l] {
						if (auto* p = RE::PlayerCharacter::GetSingleton()) {
							RemoveSet(p, &set);
						}
					});
				}
				PopID();
				SameLine();
				Text("%d. %s: %s%s", i + 1, KindName(x.kind), SetText(x.l).c_str(), i == here ? "   (in hand)" : "");
			}
			if (sets.empty()) {
				BulletText("none yet: equip something");
			}
			if (g_removeKey.own) {
				TextWrapped("In the game: hold %s and tap the key to remove the set in your hands. Equip it again and it is back on the list.", g_removeKey.name.c_str());
			}
		}
		SeparatorText("Followers");
		check("Followers get a disarmed weapon back", g_set.followerWeapons, "bFollowerWeapons");
		TextWrapped("A few seconds after a follower is disarmed, the weapon is back in the hand.");
		SeparatorText("Rearm");
		slide("Hold to rearm, hands empty or Enhanced Mode off (seconds)", g_set.holdSeconds, 0.5f, 10.0f, "%.1f", "fHoldSeconds");
		slide("Looking up starts at (degrees)", g_set.lookUpDegrees, 5.0f, 85.0f, "%.0f", "fLookUpDegrees");
		slide("Pick up a dropped weapon within (1750 = 25 m, 0 = never)", g_set.pickUpRange, 0.0f, 10000.0f, "%.0f", "fPickUpRange");
		check("A tap with empty hands or looking up equips only in combat", g_set.instantOnlyInCombat, "bInstantOnlyInCombat");
		check("Draw the weapons after rearming", g_set.drawAfter, "bDrawAfter");
		check("Show notices", g_set.notify, "bNotify");
	}

	class InputSink : public RE::BSTEventSink<RE::InputEvent*>
	{
	public:
		RE::BSEventNotifyControl ProcessEvent(RE::InputEvent* const* a_event, RE::BSTEventSource<RE::InputEvent*>*) override
		{
			auto* ue = RE::UserEvents::GetSingleton();
			for (auto* e = a_event ? *a_event : nullptr; e; e = e->next) {
				if (const auto* b = e->AsButtonEvent()) {
					SeeRemoveKey(b);  // first: both keys can be in one batch
				}
			}
			for (auto* e = a_event ? *a_event : nullptr; e; e = e->next) {
				auto* b = e->AsButtonEvent();
				if (!b || !ue || !IsOurKey(b, ue)) {
					if (b && ue && g_set.enhanced && !g_key.own && b->IsDown()) {
						LogLostKey(b, ue);
					}
					continue;
				}
				auto* p = RE::PlayerCharacter::GetSingleton();
				if (!p) {
					continue;
				}
				if (g_set.enhanced && EnhancedKey(p, b)) {
					fired_ = checkOnRelease_ = false;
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
					// version 6: out of combat the press is the game's own R only; the hold below still rearms
					if (g_set.instantOnlyInCombat && !p->IsInCombat()) {
						continue;
					}
					// version 5: looking up - the bow at once, whatever is in the hands (a bow or crossbow in hand: as always)
					if (!BowInHand(p)) {
						const float up = LookUpDegrees(p);
						if (up >= g_set.lookUpDegrees) {
							const char* why = "";
							if (!CanRearmNow(p, &why)) {
								logger::info("key pressed looking up ({:.0f} deg): not now ({})", up, why);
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
								DrawIfNotOut(!g_key.own);  // (the game draws nothing on an own hotkey)
							}
						} else {
							logger::info("key pressed with empty hands: not now ({})", why);
						}
					}
				} else if (b->IsHeld() && !fired_ && b->HeldDuration() >= g_set.holdSeconds) {
					fired_ = true;
					const char* why = "";
					if (CanRearmNow(p, &why)) {
						logger::info("key held {:.1f} s: rearming", b->HeldDuration());
						Rearm();
					} else {
						logger::info("key held {:.1f} s: not now ({})", b->HeldDuration(), why);
					}
				}
			}
			return RE::BSEventNotifyControl::kContinue;
		}

	private:
		// version 8: the key is R, but the game does not pass it on as Ready Weapon (a menu, or a script switched controls off)
		static void LogLostKey(const RE::ButtonEvent* a_b, const RE::UserEvents* a_ue)
		{
			auto* cm = RE::ControlMap::GetSingleton();
			if (cm && a_b->GetIDCode() == cm->GetMappedKey(a_ue->readyWeapon, a_b->GetDevice())) {
				const char* why = "";
				const bool  can = CanRearmNow(RE::PlayerCharacter::GetSingleton(), &why);
				logger::info("R pressed, but Skyrim does not pass it on as Ready Weapon now (it says '{}'; {})", a_b->QUserEvent().c_str(), can ? "no reason found" : why);
			}
		}

		static bool IsOurKey(const RE::ButtonEvent* a_b, const RE::UserEvents* a_ue)
		{
			return g_key.own ? a_b->GetDevice() == g_key.device && a_b->GetIDCode() == g_key.code : a_b->QUserEvent() == a_ue->readyWeapon;
		}

		bool fired_ = false;
		bool checkOnRelease_ = false;
	} g_inputSink;

	// ---------------------------------------------------------------- the co-save
	constexpr std::uint32_t kRecord = 'LOAD';
	constexpr std::uint32_t kRecordVersion = 1;  // as in versions 1 to 6, so an older Rearm still reads it
	constexpr std::uint32_t kSetsRecord = 'SETS';  // version 7: the last sets
	constexpr std::uint32_t kLostRecord = 'LOST';  // version 7: weapons knocked away and not fetched yet
	constexpr std::uint32_t kBarredRecord = 'BARR';  // version 10: sets taken off the list (older versions skip it)
	constexpr std::uint32_t kNewRecordVersion = 1;

	void WriteHand(SKSE::SerializationInterface* a_intfc, const Hand& h)
	{
		a_intfc->WriteRecordData(h.form);
		a_intfc->WriteRecordData(h.enchant);
		a_intfc->WriteRecordData(h.health);
	}

	void OnSave(SKSE::SerializationInterface* a_intfc)
	{
		Loadout                l;
		std::vector<Sets::Set> sets;
		std::vector<Lost>      lost;
		std::vector<Sets::Barred> barred;
		std::int32_t           gap = -1;
		{
			std::scoped_lock lk(g_lock);
			barred = g_e.barred;
			gap = g_e.gap;
			l = g_loadout;
			sets = g_e.sets;
			lost = g_e.lost;
		}
		if (a_intfc->OpenRecord(kRecord, kRecordVersion)) {
			WriteHand(a_intfc, l.right);
			WriteHand(a_intfc, l.left);
			a_intfc->WriteRecordData(l.ammo);
		}
		if (a_intfc->OpenRecord(kSetsRecord, kNewRecordVersion)) {
			a_intfc->WriteRecordData(static_cast<std::uint32_t>(sets.size()));
			for (const auto& s : sets) {
				a_intfc->WriteRecordData(static_cast<std::uint32_t>(s.kind));
				WriteHand(a_intfc, s.l.right);
				WriteHand(a_intfc, s.l.left);
				a_intfc->WriteRecordData(s.l.ammo);
			}
		}
		if (a_intfc->OpenRecord(kBarredRecord, kNewRecordVersion)) {
			a_intfc->WriteRecordData(gap);
			a_intfc->WriteRecordData(static_cast<std::uint32_t>(barred.size()));
			for (const auto& b : barred) {
				a_intfc->WriteRecordData(b.l.right.form);
				a_intfc->WriteRecordData(b.l.left.form);
			}
		}
		if (a_intfc->OpenRecord(kLostRecord, kNewRecordVersion)) {
			a_intfc->WriteRecordData(static_cast<std::uint32_t>(lost.size()));
			for (const auto& x : lost) {
				a_intfc->WriteRecordData(x.ref);
				a_intfc->WriteRecordData(x.base);
			}
		}
	}

	RE::FormID Resolve(SKSE::SerializationInterface* a_intfc, RE::FormID a_id)
	{
		RE::FormID out = 0;
		return a_id && a_intfc->ResolveFormID(a_id, out) ? out : 0;
	}

	void ReadHand(SKSE::SerializationInterface* a_intfc, Hand& h)
	{
		a_intfc->ReadRecordData(h.form);
		a_intfc->ReadRecordData(h.enchant);
		a_intfc->ReadRecordData(h.health);
		h.form = Resolve(a_intfc, h.form);
		h.enchant = Resolve(a_intfc, h.enchant);
	}

	void OnLoad(SKSE::SerializationInterface* a_intfc)
	{
		std::uint32_t          type, version, length;
		Loadout                l;
		std::vector<Sets::Set> sets;
		std::vector<Lost>      lost;
		std::vector<Sets::Barred> barred;
		std::int32_t           gap = -1;
		bool                   hasSets = false;
		while (a_intfc->GetNextRecordInfo(type, version, length)) {
			if (type == kRecord && version == kRecordVersion) {
				ReadHand(a_intfc, l.right);
				ReadHand(a_intfc, l.left);
				a_intfc->ReadRecordData(l.ammo);
				l.ammo = Resolve(a_intfc, l.ammo);
			} else if (type == kSetsRecord && version == kNewRecordVersion) {
				std::uint32_t n = 0;
				hasSets = true;
				a_intfc->ReadRecordData(n);
				for (std::uint32_t i = 0; i < std::min<std::uint32_t>(n, Sets::kMax); ++i) {
					Sets::Set     s;
					std::uint32_t kind = 0;
					a_intfc->ReadRecordData(kind);
					ReadHand(a_intfc, s.l.right);
					ReadHand(a_intfc, s.l.left);
					a_intfc->ReadRecordData(s.l.ammo);
					s.l.ammo = Resolve(a_intfc, s.l.ammo);
					s.kind = static_cast<Kind>(kind);
					// the mod of its weapon is gone, or the kind is not one we know: left out
					if (kind < Sets::kKinds && KindOf(s.l) == s.kind) {
						sets.push_back(s);
					}
				}
			} else if (type == kBarredRecord && version == kNewRecordVersion) {
				std::uint32_t n = 0;
				a_intfc->ReadRecordData(gap);
				a_intfc->ReadRecordData(n);
				for (std::uint32_t i = 0; i < std::min<std::uint32_t>(n, Sets::kMaxBarred); ++i) {
					Sets::Barred  b;
					RE::FormID    right = 0, left = 0;
					a_intfc->ReadRecordData(right);
					a_intfc->ReadRecordData(left);
					b.l.right.form = Resolve(a_intfc, right);
					b.l.left.form = Resolve(a_intfc, left);
					if ((b.l.right.form != 0) == (right != 0) && (b.l.left.form != 0) == (left != 0)) {  // (its mod is still there)
						barred.push_back(b);
					}
				}
			} else if (type == kLostRecord && version == kNewRecordVersion) {
				std::uint32_t n = 0;
				a_intfc->ReadRecordData(n);
				for (std::uint32_t i = 0; i < std::min<std::uint32_t>(n, 16); ++i) {
					Lost x;
					a_intfc->ReadRecordData(x.ref);
					a_intfc->ReadRecordData(x.base);
					x.ref = Resolve(a_intfc, x.ref);
					x.base = Resolve(a_intfc, x.base);
					x.actor = kPlayer;
					x.confirmed = true;
					if (x.ref && x.base) {
						lost.push_back(x);
					}
				}
			}
		}
		if (sets.empty() && !hasSets) {  // a save from before version 7: start with the loadout it has
			Sets::Set s{ l, KindOf(l) };
			if (s.kind != Kind::kRanged) {
				s.l.ammo = 0;
			}
			Sets::Push(sets, s);
		}
		std::scoped_lock lk(g_lock);
		g_loadout = l;
		g_e.sets = std::move(sets);
		g_e.lost = std::move(lost);
		g_e.barred = std::move(barred);
		g_e.gap = gap >= 0 && gap <= static_cast<int>(Sets::kMax) ? gap : -1;
		g_loadedAt = Clock::now();
		logger::info("loaded: right {:08X}, left {:08X}, ammo {:08X}; {} sets, {} taken off the list, {} weapons knocked away", l.right.form, l.left.form, l.ammo,
			g_e.sets.size(), g_e.barred.size(), g_e.lost.size());
	}

	void OnRevert(SKSE::SerializationInterface*)
	{
		std::scoped_lock lk(g_lock);
		g_loadout = {};
		g_e = {};
	}

	void OnMessage(SKSE::MessagingInterface::Message* a_msg)
	{
		switch (a_msg->type) {
		case SKSE::MessagingInterface::kDataLoaded:
			RE::ScriptEventSourceHolder::GetSingleton()->AddEventSink<RE::TESEquipEvent>(&g_equipSink);
			RE::BSInputDeviceManager::GetSingleton()->AddEventSink(&g_inputSink);
			RE::ScriptEventSourceHolder::GetSingleton()->AddEventSink<RE::TESContainerChangedEvent>(&g_containerSink);
			if (auto* ui = RE::UI::GetSingleton()) {
				ui->AddEventSink<RE::MenuOpenCloseEvent>(&g_menuSink);
			}
			ReadyWeaponHook::Install();
			if (SKSEMenuFramework::IsInstalled()) {
				SKSEMenuFramework::SetSection("Quick Draw Rearm");
				SKSEMenuFramework::AddSectionItem("Settings", RenderPage);
				logger::info("page added to the F1 menu");
			}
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
					g_loadedAt = Clock::now();
					empty = !g_loadout.any();
				}
				if (empty) {
					SKSE::GetTaskInterface()->AddTask([] { Snapshot(); });  // a save from before Rearm: what is in the hands now
				}
				MarkHistory();
				if (g_set.enhanced) {
					WatchHands();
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
	logger::info("Rearm 10 loading; game runtime {}", REL::Module::get().version().string());
	LoadSettings();
	auto* ser = SKSE::GetSerializationInterface();
	ser->SetUniqueID('RARM');
	ser->SetSaveCallback(OnSave);
	ser->SetLoadCallback(OnLoad);
	ser->SetRevertCallback(OnRevert);
	SKSE::GetMessagingInterface()->RegisterListener(OnMessage);
	return true;
}
