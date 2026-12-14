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
		Object.assign({ formID, listIndex: 0, name, count: 1, kind: "item", equipped: false, favorite: false, tier, icon }, extra || {});

	// tiers: 0 Common, 1 Uncommon, 2 Rare, 3 Epic, 4 Legendary, 5 Mythic. weapons use the shipped icon pack
	const P = "icons/Skyrim Weapon Icons/";
	const dawn = item(15, "Dawnbreaker", 5, P + "1 Mythic/Dawnbreaker.png", { equipped: true, favorite: true });
	const bow = item(30, "Daedric Bow", 4, P + "2 Legendary/Daedric_Bow.png");
	const arrows = item(31, "Daedric Arrow", 4, "", { equipped: true, count: 48 });
	const dagger = item(32, "Dragonbone Dagger", 4, P + "2 Legendary/Dragonbone_Dagger.png");
	const spark = item(33, "Lightning Bolt", 3, "", { equipped: true, kind: "spell" });
	const helm = item(3, "Diadem of the Savant", 4, "", { equipped: true });
	const body = item(4, "Nordic Carved Armor", 0, "", { equipped: true });
	const hands = item(5, "Nordic Carved Gauntlets", 0, "", { equipped: true });
	const feet = item(6, "Nordic Carved Boots", 0, "", { equipped: true });
	const neck = item(7, "Amulet of Mara", 5, "", { equipped: true });
	const ring = item(8, "Silver Sapphire Ring", 4, "", { equipped: true });
	const shout = item(9, "Unrelenting Force", 5, "", { equipped: true, kind: "shout" });

	const box = (i, label, left, row, eq, items, extra) =>
		Object.assign(
			{
				box: i, label, left, row, quick: false, inHand: true, available: true, note: "",
				name: eq ? eq.name : "", formID: eq ? eq.formID : 0, listIndex: 0, count: eq ? eq.count : 1, tier: eq ? eq.tier : 0,
				icon: eq ? eq.icon : "", items: items,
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
				dawn, item(12, "Iron Sword", 0, P + "6 Common/Iron_Sword.png"), item(13, "Steel War Axe", 0, P + "6 Common/Steel_War_Axe.png", { count: 2 }),
				item(14, "Chillrend", 5, P + "1 Mythic/Chillrend.png"), Object.assign({}, bow), Object.assign({}, dagger),
				item(16, "Ebony Mace", 3, P + "3 Epic/Ebony_Mace.png"), item(18, "Firebolt", 2, "", { kind: "spell" }),
			]),
			box(2, "Bow", true, 2, bow, [bow, item(34, "Ebony Bow", 3, P + "3 Epic/Ebony_Bow.png"), item(35, "Nightingale Bow", 5, P + "1 Mythic/Nightingale_Bow.png")],
				{ quick: true, inHand: false }),
			box(3, "Ammo", true, 3, arrows, [arrows, item(36, "Iron Arrow", 0, "", { count: 112 }), item(37, "Glass Arrow", 2, "", { count: 12 })]),
			box(4, "Dagger", true, 4, dagger, [dagger, item(38, "Glass Dagger", 2, P + "4 Rare/Glass_Dagger.png")], { quick: true, inHand: false }),
			box(5, "Left Hand", true, 5, spark, [spark, item(20, "Iron Dagger", 0, P + "6 Common/Iron_Dagger.png"), item(21, "Torch", 0, "", { count: 3 })]),
			box(6, "Head", false, 0, helm, [helm, item(23, "Iron Helmet", 0, "")]),
			box(7, "Chest", false, 1, body, [body, item(24, "Leather Armor", 0, "")]),
			box(8, "Hands", false, 2, hands, [hands]),
			box(9, "Feet", false, 3, feet, [feet, item(25, "Fur Shoes", 0, "")]),
			box(10, "Amulet", false, 4, neck, [neck]),
			box(11, "Ring", false, 5, ring, [ring, item(22, "Gold Ring", 0, "")]),
		],
	};

	const cards = {
		15: { type: "Sword", stats: [["Damage", "12"], ["Weight", "10"], ["Value", "740"]], effects: ["Undead targets take 10 points of sun damage and may explode."], description: "Meridia's blade of light." },
	};
	const names = {};
	state.boxes.forEach((b) => b.items.forEach((it) => (names[it.formID] = it)));

	window.magelightDemoSend = (text) => {
		const [verb, a, b] = text.split(" ");
		if (verb !== "card") return;
		const it = names[a] || { name: "?", tier: 0 };
		const extra = cards[a] || { type: "Armor", stats: [["Armor", "29"], ["Weight", "8"], ["Value", "400"]], effects: [], description: "" };
		const tierName = ["Common", "Uncommon", "Rare", "Epic", "Legendary", "Mythic"][it.tier || 0];
		setTimeout(
			() => window.ECM_DEMO.onCard(JSON.stringify(Object.assign({ formID: +a, listIndex: +b, name: it.name, tier: it.tier, tierName }, extra))),
			30
		);
	};

	window.ECM_DEMO.onState(JSON.stringify(state));
})();
