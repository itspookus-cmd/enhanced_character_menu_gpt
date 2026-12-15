// Made-up gear for looking at the page in a browser, without the game. app.js loads this only when Magelight isn't there.
// It isn't shipped. In the game the character and Menu Studio's backdrop show through the page; here a dark backdrop
// and an outline stand in for them.
(function () {
	"use strict";
	document.body.style.background = "radial-gradient(ellipse at 50% 40%, #3a4c5a 0%, #1b2833 45%, #0b1218 100%)";
	const stand = document.createElement("div");
	stand.style.cssText =
		"position:fixed;left:50%;top:13%;width:18vh;height:74vh;transform:translateX(-50%);border-radius:9vh 9vh 3vh 3vh;" +
		"background:linear-gradient(180deg,rgba(150,170,185,.16),rgba(150,170,185,.05));border:1px dashed rgba(200,220,230,.25);";
	document.body.insertBefore(stand, document.body.firstChild);

	const item = (formID, name, tier, icon, extra) =>
		Object.assign(
			{ formID, listIndex: 0, name, count: 1, kind: "item", equipped: false, favorite: false, tier, quality: 0, enchanted: false, icon },
			extra || {}
		);

	// tiers: 0 Common, 1 Uncommon, 2 Rare, 3 Epic, 4 Legendary, 5 Mythic, 6 Unclassified. pictures from the shipped Northglass pack
	const N = "icons/Northglass/";
	const dawn = item(15, "Dawnbreaker", 5, N + "Weapons/Sword/Dawnbreaker.png", { equipped: true, favorite: true, enchanted: true, quality: 4 });
	const spark = item(33, "Lightning Bolt", 3, "", { equipped: true, kind: "spell" });
	const helm = item(3, "Daedric Helmet", 4, N + "Armor/Head/Daedric_Helmet.png", { equipped: true, quality: 1 });
	const body = item(4, "Steel Plate Armor", 2, N + "Armor/Body/Steel_Plate_Armor.png", { equipped: true, quality: 3 });
	const hands = item(5, "Ebony Gauntlets", 3, N + "Armor/Hands/Ebony_Gauntlets.png", { equipped: true });
	const feet = item(6, "Steel Plate Boots", 2, N + "Armor/Feet/Steel_Plate_Boots.png", { equipped: true, quality: 2 });
	const neck = item(7, "Amulet of Mara", 2, N + "Jewelry/Amulet/Amulet_of_Articulation.png", { equipped: true, enchanted: true });
	const ring = item(8, "Silver Sapphire Ring", 2, N + "Jewelry/Ring/Nightweavers_Band.png", { equipped: true, enchanted: true });
	const shout = item(9, "Unrelenting Force", 5, "", { equipped: true, kind: "shout" });

	const box = (i, label, left, row, eq, items, extra) =>
		Object.assign(
			{
				box: i, label, left, row, spare: false, available: true, note: "",
				name: eq ? eq.name : "", formID: eq ? eq.formID : 0, listIndex: 0, count: eq ? eq.count : 1, tier: eq ? eq.tier : 0,
				icon: eq ? eq.icon : "", quality: eq ? eq.quality : 0, enchanted: eq ? eq.enchanted : false, items: items,
			},
			extra || {}
		);

	const state = {
		layout: {
			boxSize: 74, boxGap: 9, leftX: -380, rightX: 380, columnY: 9, boxOpacity: 0.55, showLabels: true, showCounts: true,
			showIcons: true, gridColumns: 4, gridRows: 4, cellScale: 0.72, rows: 6, offsets: [],
		},
		player: { name: "Astrid", race: "Nord", level: 42, xp: 0.93, armor: 386, health: 320, magicka: 180, stamina: 250, weight: 184, weightMax: 350, gold: 12480 },
		boxes: [
			box(0, "Power", true, 0, shout, [shout, item(10, "Fire Breath", 5, "", { kind: "shout" }), item(11, "Battle Cry", 4, "", { kind: "spell" })]),
			box(1, "Right Hand", true, 1, dawn, [
				dawn,
				item(14, "Chillrend", 4, N + "Weapons/Sword/Chillrend.png", { enchanted: true, quality: 6 }),
				item(30, "Daedric Bow", 4, N + "Weapons/Bow/Daedric_Bow.png"),
				item(16, "Ebony Mace", 3, N + "Weapons/Mace/Ebony_Mace.png", { quality: 2 }),
				item(17, "Glass Sword", 3, N + "Weapons/Sword/Glass_Sword.png", { quality: 5 }),
				item(19, "Steel Sword of Flames", 1, N + "Weapons/Sword/Blade_of_Falkreath.png", { quality: 3, enchanted: true }),
				item(12, "Iron Sword", 0, N + "Weapons/Sword/Iron_Sword.png"),
				item(13, "Steel War Axe", 1, N + "Weapons/War Axe/Axe_of_Eastmarch.png", { count: 2 }),
				item(26, "Stalhrim Sword", 6, ""),
				item(18, "Firebolt", 2, "", { kind: "spell" }),
			]),
			box(2, "Left Hand", true, 2, spark, [
				spark, item(27, "Dwarven Shield", 2, N + "Armor/Shield/Dwarven_Shield.png", { quality: 2 }),
				item(20, "Iron Dagger", 0, N + "Weapons/Dagger/Iron_Dagger.png"), item(21, "Torch", 6, "", { count: 3 }),
			]),
			box(3, "Ammo", true, 3, null, [item(103, "Steel Arrow", 1, "", { count: 9 })]),
			box(4, "Potions", true, 4, null, [item(104, "Potion of Healing", 6, "", { count: 8 })]),
			box(5, "Food", true, 5, null, [item(105, "Apple", 6, "", { count: 7 })]),
			box(6, "Head", false, 0, helm, [
				helm, item(28, "Glass Helmet", 3, N + "Armor/Head/Glass_Helmet.png", { quality: 4 }),
				item(23, "Iron Helmet", 0, N + "Armor/Head/Iron_Helmet.png", { quality: 6 }),
			]),
			box(7, "Chest", false, 1, body, [body, item(24, "Ebony Mail", 5, N + "Armor/Body/Ebony_Mail.png", { enchanted: true })]),
			box(8, "Hands", false, 2, hands, [hands, item(29, "Steel Plate Gauntlets", 2, N + "Armor/Hands/Steel_Plate_Gauntlets.png")]),
			box(9, "Feet", false, 3, feet, [feet, item(25, "Fur Shoes", 0, N + "Armor/Feet/Fur_Boots.png")]),
			box(10, "Amulet", false, 4, neck, [neck]),
			box(11, "Ring", false, 5, ring, [ring, item(22, "Gold Ring", 1, N + "Jewelry/Ring/Asgeirs_Wedding_Band.png")]),
		],
	};

	// made-up damage and armour, as the inventory would show them
	const STATS = { 15: 24, 14: 31, 30: 26, 16: 22, 17: 23, 19: 15, 12: 9, 13: 11, 20: 6, 3: 27, 28: 24, 23: 18, 4: 52, 24: 49, 5: 21, 29: 17, 6: 18, 25: 4, 27: 30 };
	const EFFECTS = { 15: ["Undead targets take 10 points of sun damage and may explode."], 14: ["Target takes 30 points of frost damage."],
		19: ["Burns the target for 10 points."], 24: ["Muffle. 20% damage reflected."], 7: ["Restoration spells are 10% stronger."] };
	const QUALITY = ["", "Fine", "Superior", "Exquisite", "Flawless", "Epic", "Legendary"];
	const names = {};
	state.boxes.forEach((b) => b.items.forEach((it) => (names[it.formID] = it)));

	window.magelightDemoSend = (text) => {
		const [verb, a, b] = text.split(" ");
		if (verb !== "card") return;
		const it = names[a] || { name: "?", tier: 6, quality: 0, enchanted: false };
		const weapon = [15, 14, 30, 16, 17, 19, 12, 13, 20].includes(+a);
		const value = STATS[a];
		const statLabel = value === undefined ? "" : weapon ? "Damage" : "Armor";
		const stats = (statLabel ? [[statLabel, String(value)]] : []).concat([["Weight", "8"], ["Value", "400"]]);
		const card = {
			formID: +a, listIndex: +b, name: it.name, tier: it.tier, tierName: ["Common", "Uncommon", "Rare", "Epic", "Legendary", "Mythic", "Unclassified"][it.tier],
			quality: it.quality, qualityName: QUALITY[it.quality], enchanted: it.enchanted, type: weapon ? "Sword" : "Armor",
			statLabel, statValue: value || 0, stats, effects: EFFECTS[a] || [], description: "",
		};
		setTimeout(() => window.ECM_DEMO.onCard(JSON.stringify(card)), 30);
	};

	// demo.js?bare (index.html#bare): nothing worn on the right, to see the empty boxes' glyphs
	if (location.hash === "#bare") {
		state.boxes.slice(6).forEach((b) => Object.assign(b, { name: "", formID: 0, icon: "", items: [] }));
	}
	window.ECM_DEMO.onState(JSON.stringify(state));
})();
