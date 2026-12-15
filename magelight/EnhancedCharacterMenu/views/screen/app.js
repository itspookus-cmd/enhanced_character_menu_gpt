// Enhanced Character Menu: the character screen page.
//
// The plugin sends 'ecm_state' (the layout, the player's name, level and stats, and each box with what's in it and what
// else fits) whenever it changes, and 'ecm_card' (an item's details) when asked. The page sends "<command> <args>" on
// 'ecm_send': frame, equip, unequip, favorite, card, menu, zoom, close, ready. See src/Page.h in the plugin.
(function () {
	"use strict";

	const ML = window.magelight || null;
	const send = (text) => {
		if (ML) {
			ML.send("ecm_send", text);
		} else if (window.magelightDemoSend) {
			window.magelightDemoSend(text); // demo.js, in a browser
		}
	};

	const STAGE_HEIGHT = 720;
	const CLOSE_DELAY = 350; // ms the grid stays after the cursor leaves it and its box
	const POWER_BOX = 0; // powers and shouts can't be taken off, only swapped
	const DEFAULT_PICK = 1; // the right hand's box is picked until the cursor first goes over a box

	const $ = (sel, root) => (root || document).querySelector(sel);
	const el = (tag, cls, text) => {
		const e = document.createElement(tag);
		if (cls) e.className = cls;
		if (text !== undefined) e.textContent = text;
		return e;
	};
	const svg = (inner) => `<svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.8" stroke-linecap="round" stroke-linejoin="round">${inner}</svg>`;

	// each slot's glyph: drawn for this mod, simple strokes
	const GLYPHS = {
		"Ammo": svg('<path d="M4 20 19 5M13 5l7-1-1 7-2-4zM5 15l4-4v4l4 0-4 4H5z"/>'),
		"Potions": svg('<path d="M9 3h6M10 3v6a6.5 6.5 0 1 0 4 0V3M6 14q3-2 6 0t6 0"/>'),
		"Food": svg('<path d="M3 12h18q-1 7-9 7t-9-7zM7 20h10M9 9c-4-3 2-3 0-6M15 9c-4-3 2-3 0-6"/>'),
		"Power": svg('<path d="M12 2.5c1.6 4.4 6.5 6 6.5 11.3a6.5 6.5 0 0 1-13 0c0-3.4 2.4-5.4 3.4-8 .9 2.2 1.8 3.4 3.1 3.6.2-2.1-.2-4.6 0-6.9z"/>'),
		"Right Hand": svg('<path d="M20 4 9.8 14.2M7.2 11.6l5.2 5.2M8.4 15.6 4 20"/><path d="M20 4l-.6 3.4L10.6 16"/>'),
		"Left Hand": svg('<path d="M12 3.5a8.5 8.5 0 1 0 8.5 8.5 5.6 5.6 0 1 1-5.6-5.6 2.8 2.8 0 1 0 2.8 2.8"/>'),
		// a horned Nord helm: dome, curled horns, brow band and nose guard, a small gem on the forehead
		"Head": svg('<path d="M6.8 19.5v-6.3C6.8 9 9.1 6.4 12 6.4s5.2 2.6 5.2 6.8v6.3l-2.6 1v-5.6H9.4v5.6z"/><path d="M9.4 14.9h5.2M12 14.9v4.4"/><path d="M7.1 10.8C4.3 10.6 2.6 8.3 2.7 4.3c1 2.2 2.6 3.3 5.4 3.6M16.9 10.8c2.8-.2 4.5-2.5 4.4-6.5-1 2.2-2.6 3.3-5.4 3.6"/><path d="M12 8.2l1 1.3-1 1.3-1-1.3z"/>'),
		// a cuirass: tapered breastplate, rounded pauldrons, a belt, a gem on the chest
		"Chest": svg('<path d="M8.2 5.2c.9 1.7 6.7 1.7 7.6 0l1.6 5-1 8.8c-2.8 1.4-6 1.4-8.8 0l-1-8.8z"/><path d="M8.2 5.2C6 5 3.8 6.2 3.4 8.8l3.2 1.4M15.8 5.2c2.2-.2 4.4 1 4.8 3.6l-3.2 1.4"/><path d="M7.5 16h9"/><path d="M12 9.4l1.2 1.6-1.2 1.6-1.2-1.6z"/>'),
		// a gauntlet: cuff, four plated fingers and the thumb, a gem on the back of the hand
		"Hands": svg('<path d="M7.4 20.6h9v-3.3h-9z"/><path d="M7.6 17.3V6.4c0-1.3 2.2-1.3 2.2 0v-.8c0-1.3 2.2-1.3 2.2 0v.8c0-1.3 2.2-1.3 2.2 0v2c0-1.3 2-1.3 2 0v5.2c0 1.4-.3 2.7-.8 3.7"/><path d="M7.6 12.4c-1.2-1-2.8-.9-3 .2 1 1.3 2 2.7 3 4.7"/><path d="M9.8 6.4v2.2M12 5.6v2.6M14.2 6.4v2.2"/><path d="M11.9 11.6l1 1.3-1 1.3-1-1.3z"/>'),
		// a boot: shaft with a cuff, foot and sole, a gem on the shaft
		"Feet": svg('<path d="M8.4 3.6h6.2v9.6l4.6 2.1c.9.4 1.4 1.2 1.4 2.1v2.3H6.8v-6.2l1.6-1.8z"/><path d="M8.4 6.4h6.2M6.8 17.6h13.8"/><path d="M11.5 8.3l1 1.3-1 1.3-1-1.3z"/>'),
		"Amulet": svg('<path d="M5 3c1 6 4 9.5 7 10.5 3-1 6-4.5 7-10.5"/><path d="M12 13.5 15.2 17 12 21l-3.2-4z"/>'),
		"Ring": svg('<circle cx="12" cy="14.5" r="6"/><path d="M9.3 6.4 12 3.5l2.7 2.9L12 8.8z"/>'),
	};
	// the favourite mark, and the enchantment star from the owner's frame design
	const HEART = '<svg viewBox="0 0 24 24"><path fill="currentColor" d="M12 21C5 15.5 2 12 2 8.2 2 5.3 4.3 3 7.1 3 9 3 10.8 4 12 5.7 13.2 4 15 3 16.9 3 19.7 3 22 5.3 22 8.2 22 12 19 15.5 12 21z"/></svg>';
	const ENCH = '<svg viewBox="0 0 8 8" aria-hidden="true"><path d="M.5 4H7.5M4 .5V7.5M1.5 1.5 6.5 6.5M6.5 1.5 1.5 6.5"/></svg>';

	// rarity names by the plugin's tier number (ItemInfo::Tier), and smithing quality numerals
	const TIERS = ["Common", "Uncommon", "Rare", "Epic", "Legendary", "Mythic", "Unclassified"];
	const ROMAN = ["", "I", "II", "III", "IV", "V", "VI"];
	const tierOf = (t) => (t >= 0 && t <= 6 ? t : 6);
	const rarityText = (item) => TIERS[tierOf(item.tier)] + (item.quality > 0 ? " " + ROMAN[Math.min(6, item.quality)] : "");

	const screen = $("#screen");
	const boxesRoot = $("#boxes");
	const focus = $("#focus");
	const grid = $("#grid");
	const gridCells = $(".grid-cells", grid);
	const card = $("#card");
	const stats = $("#stats");
	const banner = $("#banner");

	let state = null;
	const tiles = []; // one per box: { tile, label }
	let openBox = -1; // the box whose grid shows
	let gridScroll = 0; // rows scrolled
	let overBox = -1; // the box under the cursor
	let lastPick = DEFAULT_PICK; // the box last hovered: the gold corners stay on it after the cursor leaves
	let overGrid = false;
	let closeTimer = 0;
	let hovered = null; // what E, F and R act on: { box, item } (item: a grid cell's, or null for the box's own)
	let cardFor = null; // { formID, listIndex, box, hint, item }
	let pinned = false; // R keeps the card where it is
	const cards = new Map(); // "formID:listIndex" -> card JSON from the plugin

	// ---- sizes: the layout is in a 1280x720 stage's units round the screen's centre

	function scale() {
		return window.innerHeight / STAGE_HEIGHT;
	}

	function rows() {
		return (state && state.layout.rows) || 6;
	}

	// a column's centre, in stage units from the screen's centre. on a narrow screen (4:3, 5:4) the columns move in so the
	// slot names beside them still fit
	const LABEL_ROOM = 125;
	function columnX(left) {
		const L = state.layout;
		const half = window.innerWidth / 2 / scale();
		const most = half - L.boxSize / 2 - LABEL_ROOM;
		return left ? Math.max(L.leftX, -most) : Math.min(L.rightX, most);
	}

	// a box's square on screen
	function boxRect(index) {
		const L = state.layout;
		const b = state.boxes[index];
		const s = scale();
		const size = L.boxSize * s;
		const gap = L.boxGap * s;
		const column = rows() * size + (rows() - 1) * gap;
		const off = (L.offsets && L.offsets[index]) || [0, 0];
		const cx = window.innerWidth / 2 + (columnX(b.left) + off[0]) * s;
		const top = window.innerHeight / 2 - column / 2 + (L.columnY + off[1]) * s + b.row * (size + gap);
		return { left: cx - size / 2, top: top, width: size, height: size };
	}

	function columnSpan() {
		const L = state.layout;
		const s = scale();
		const size = L.boxSize * s;
		const column = rows() * size + (rows() - 1) * L.boxGap * s;
		const top = window.innerHeight / 2 - column / 2 + L.columnY * s;
		return { top: top, bottom: top + column };
	}

	function place(e, r) {
		e.style.left = r.left + "px";
		e.style.top = r.top + "px";
		e.style.width = r.width + "px";
		e.style.height = r.height + "px";
	}

	function iconUrl(path) {
		// paths come from the mod's folder; this page is two folders down
		return "../../" + path.split("/").map(encodeURIComponent).join("/");
	}

	// ---- a tile's look, the owner's frame design: the rarity colour behind the transparent picture (or the name until
	// there's a picture), the enchantment star upper left, the quality numeral lower right. an empty box shows its glyph

	function fillTile(tile, item, opts) {
		tile.textContent = "";
		tile.className = "tile";
		if (opts.unavailable) tile.classList.add("unavailable");
		if (!item) {
			if (opts.glyph) tile.insertAdjacentHTML("beforeend", `<div class="glyph">${opts.glyph}</div>`);
			return;
		}
		tile.classList.add("filled", "r" + tierOf(item.tier));
		const art = el("div", "art");
		tile.appendChild(art);
		if (state.layout.showIcons && item.icon) {
			const img = el("img");
			img.src = iconUrl(item.icon);
			img.onerror = () => {
				img.remove();
				addName(art, item.name);
			};
			art.appendChild(img);
		} else {
			addName(art, item.name);
		}
		if (item.enchanted) {
			tile.classList.add("enchanted");
			tile.insertAdjacentHTML("beforeend", `<div class="ench">${ENCH}</div>`);
		}
		if (item.quality > 0) tile.appendChild(el("div", "numeral", ROMAN[Math.min(6, item.quality)]));
		if (opts.kind) tile.appendChild(el("div", "kind", opts.kind));
		else if (opts.count > 1) tile.appendChild(el("div", "count", String(opts.count)));
		if (opts.favorite) tile.insertAdjacentHTML("beforeend", `<div class="fav">${HEART}</div>`);
		if (opts.equipped) tile.classList.add("equipped");
	}

	// the name, its font shrunk until its longest word fits the tile (down to 60%)
	function addName(tile, name) {
		const div = el("div", "name", name);
		tile.appendChild(div);
		requestAnimationFrame(() => {
			const base = parseFloat(getComputedStyle(div).fontSize);
			let size = base;
			while (size > base * 0.6 && (div.scrollWidth > div.clientWidth + 1 || div.scrollHeight > div.clientHeight + 1)) {
				size -= base * 0.05;
				div.style.fontSize = size + "px";
			}
		});
	}

	// the box's own item, as the scan lists it (for its favourite mark)
	function boxCandidate(box) {
		if (!box.name) return null;
		return box.items.find((it) => it.formID === box.formID && it.listIndex === box.listIndex) || null;
	}

	function equippedItem(box) {
		if (!box.name) return null;
		const c = boxCandidate(box);
		return {
			name: box.name, tier: box.tier, quality: box.quality, enchanted: box.enchanted, icon: box.icon,
			formID: box.formID, listIndex: box.listIndex, favorite: !!(c && c.favorite),
		};
	}

	function othersCount(box) {
		return box.items.filter((it) => !(it.equipped && it.formID === box.formID)).length;
	}

	// ---- the boxes

	function buildBoxes() {
		boxesRoot.textContent = "";
		tiles.length = 0;
		state.boxes.forEach((box, i) => {
			const tile = el("div", "tile");
			const label = el("div", "label " + (box.left ? "left" : "right"));
			label.append(el("div", "item"), el("div", "rarity"), el("div", "slot"), el("div", "more"));
			if (box.spare) {
				// empty and inert for now
				tile.classList.add("spare");
				label.classList.add("hidden");
				boxesRoot.append(label, tile);
				tiles.push({ tile, label });
				return;
			}
			tile.addEventListener("mouseenter", () => onBoxEnter(i));
			tile.addEventListener("mouseleave", () => {
				if (overBox === i) overBox = -1;
				if (hovered && hovered.box === i && !hovered.item) hovered = null;
				renderPick();
				scheduleClose();
			});
			tile.addEventListener("mousedown", (ev) => {
				if (ev.button === 2) unequipBox(i);
				else if (ev.button === 0) clickBox(i);
			});
			tile.addEventListener("contextmenu", (ev) => ev.preventDefault());
			boxesRoot.append(label, tile);
			tiles.push({ tile, label });
		});
	}

	function renderBoxes() {
		const L = state.layout;
		const s = scale();
		document.documentElement.style.setProperty("--s", s + "px");
		document.documentElement.style.setProperty("--box", String(L.boxSize));
		document.documentElement.style.setProperty("--empty-alpha", String(L.boxOpacity));
		screen.classList.toggle("narrow", window.innerWidth / s < 1180);
		state.boxes.forEach((box, i) => {
			const t = tiles[i];
			const r = boxRect(i);
			place(t.tile, r);
			if (box.spare) {
				t.tile.className = "tile spare";
				t.tile.textContent = "";
				return;
			}
			const item = box.available ? equippedItem(box) : null;
			fillTile(t.tile, item, {
				glyph: GLYPHS[box.label] || "",
				unavailable: !box.available,
				favorite: item && item.favorite,
				count: box.label === "Ammo" ? box.count : 1,
			});
			if (openBox === i) t.tile.classList.add("open");

			// the slot's name outside the column, centred on its box
			t.label.classList.toggle("hidden", !L.showLabels);
			$(".item", t.label).textContent = box.name || "";
			$(".rarity", t.label).textContent = item ? rarityText(item) : "";
			$(".slot", t.label).textContent = box.available ? box.label : box.note || box.label;
			const n = box.available ? othersCount(box) : 0;
			const more = $(".more", t.label);
			more.textContent = n > 0 ? `+${n} more` : "";
			more.classList.toggle("hidden", !L.showCounts || n === 0);
			t.label.style.top = r.top + "px";
			t.label.style.height = r.height + "px";
			if (box.left) {
				t.label.style.left = "";
				t.label.style.right = window.innerWidth - r.left + 16 * s + "px";
			} else {
				t.label.style.right = "";
				t.label.style.left = r.left + r.width + 16 * s + "px";
			}
		});
		renderPick();
		renderSurround();
	}

	// the picked box: the one under the cursor, else the one last hovered (the right hand at first). it gets the gold
	// corners, and its item's name over the slot name
	function pickedBox() {
		if (overBox >= 0) return overBox;
		return state && state.boxes[lastPick] ? lastPick : -1;
	}

	function renderPick() {
		if (!state) return;
		const p = pickedBox();
		tiles.forEach((t, i) => t.label.classList.toggle("picked", i === p && !!state.boxes[i].name));
		if (p < 0) {
			focus.classList.add("hidden");
			return;
		}
		const r = boxRect(p);
		const pad = 7 * scale();
		place(focus, { left: r.left - pad, top: r.top - pad, width: r.width + 2 * pad, height: r.height + 2 * pad });
		focus.classList.remove("hidden");
	}

	// ---- the header, the stats beside the right column, the banner, the footer

	function renderSurround() {
		const L = state.layout;
		const P = state.player || {};
		const s = scale();

		$(".pname").textContent = P.name || "";
		$(".race").textContent = P.race || "";
		$(".lvl").textContent = P.level != null ? String(P.level) : "";
		$(".xp i").style.width = Math.round(Math.max(0, Math.min(1, P.xp || 0)) * 1000) / 10 + "%";

		$(".armor-value", stats).textContent = P.armor != null ? String(P.armor) : "";
		$(".health span", stats).textContent = P.health != null ? String(P.health) : "";
		$(".magicka span", stats).textContent = P.magicka != null ? String(P.magicka) : "";
		$(".stamina span", stats).textContent = P.stamina != null ? String(P.stamina) : "";

		const span = columnSpan();
		const rightInner = window.innerWidth / 2 + columnX(false) * s - (L.boxSize * s) / 2;
		stats.style.right = window.innerWidth - (rightInner - 38 * s) + "px";
		stats.style.top = span.top + 18 * s + "px";

		banner.style.left = window.innerWidth / 2 - banner.offsetWidth / 2 + "px";
		banner.style.top = span.bottom - 52 * s + "px";

		const carry = $("#bottom .carry");
		$(".weight", carry).textContent = P.weightMax ? `${P.weight} / ${P.weightMax}` : "";
		carry.classList.toggle("heavy", !!P.weightMax && P.weight > P.weightMax);
		$("#bottom .coins").textContent = P.gold != null ? Number(P.gold).toLocaleString("en-US") : "";
	}

	document.querySelectorAll("[data-menu]").forEach((b) =>
		b.addEventListener("click", () => {
			send(`menu ${b.dataset.menu}`);
		})
	);

	// ---- what the boxes do

	function boxHint(i) {
		return i === POWER_BOX ? "" : "Right-click to take it off";
	}

	function onBoxEnter(i) {
		overBox = i;
		lastPick = i;
		hovered = { box: i, item: null };
		clearTimeout(closeTimer);
		openGrid(i);
		renderPick();
		const box = state.boxes[i];
		if (box.available && box.name) {
			showCard({ formID: box.formID, listIndex: box.listIndex, name: box.name, tier: box.tier, icon: box.icon }, i, boxHint(i));
		} else {
			hideCard();
		}
	}

	function clickBox(i) {
		openGrid(i);
	}

	function unequipBox(i) {
		const box = state.boxes[i];
		if (i === POWER_BOX || !box.available || !box.name) return;
		send(`unequip ${i} ${box.formID} ${box.listIndex}`);
	}

	// ---- the grid: everything else that fits the hovered box, on the column's outer side

	function openGrid(i) {
		const box = state.boxes[i];
		if (!box.available) {
			closeGrid();
			return;
		}
		if (openBox !== i) gridScroll = 0;
		openBox = i;
		tiles.forEach((t, j) => t.tile.classList.toggle("open", j === i));
		renderGrid();
	}

	function closeGrid() {
		if (hovered && hovered.item) hovered = null;
		overGrid = false;
		openBox = -1;
		grid.classList.add("hidden");
		tiles.forEach((t) => t.tile.classList.remove("open"));
		renderPick();
	}

	function scheduleClose() {
		clearTimeout(closeTimer);
		closeTimer = setTimeout(() => {
			if (overBox < 0 && !overGrid) {
				closeGrid();
				if (!pinned) hideCard();
			}
		}, CLOSE_DELAY);
	}

	function canUnequip(item) {
		return item.equipped && openBox !== POWER_BOX && item.kind === "item";
	}

	function itemHint(item) {
		let hint = [4, 5].includes(openBox) ? "Click or E to use one" : item.equipped ? (canUnequip(item) ? "Equipped. Right-click to take it off" : "Equipped") : "Click or E to equip";
		if (item.count > 1) hint = `You have ${item.count}. ${hint}`;
		return hint + (item.favorite ? ". A favourite (F)" : ". F to favourite");
	}

	function renderGrid() {
		if (openBox < 0 || !state) return;
		const L = state.layout;
		const box = state.boxes[openBox];
		const items = box.items;
		const s = scale();
		const cell = L.boxSize * L.cellScale * s;
		const gap = 6 * s;
		// as many columns as fit between the box and the screen's edge, up to the setting: the grid never covers its column
		const r = boxRect(openBox);
		const room = box.left ? r.left - 10 * s - 4 : window.innerWidth - (r.left + r.width + 10 * s) - 4;
		const fit = Math.floor((room - 22 * s + gap) / (cell + gap));
		const cols = Math.max(1, Math.min(L.gridColumns, fit));
		const rowsAll = Math.max(1, Math.ceil(items.length / cols));
		const visible = Math.min(rowsAll, Math.max(1, L.gridRows));
		gridScroll = Math.max(0, Math.min(gridScroll, rowsAll - visible));

		$(".grid-title", grid).textContent = box.label;
		$(".grid-count", grid).textContent = items.length === 1 ? "1 item" : items.length + " items";
		gridCells.textContent = "";

		gridCells.style.width = cols * cell + (cols - 1) * gap + "px";
		if (items.length === 0) {
			gridCells.style.height = "";
			gridCells.appendChild(el("div", "grid-empty", "Nothing else fits here."));
		} else {
			gridCells.style.height = visible * cell + (visible - 1) * gap + "px";
			const first = gridScroll * cols;
			const last = Math.min(items.length, first + visible * cols);
			for (let n = first; n < last; n++) {
				const item = items[n];
				const k = n - first;
				const tile = el("div", "tile");
				place(tile, { left: (k % cols) * (cell + gap), top: Math.floor(k / cols) * (cell + gap), width: cell, height: cell });
				tile.style.setProperty("--box", String(L.boxSize * L.cellScale));
				fillTile(tile, item, {
					count: item.count,
					equipped: item.equipped,
					favorite: item.favorite,
					kind: item.kind === "spell" ? "Spell" : item.kind === "shout" ? "Shout" : "",
				});
				tile.addEventListener("mouseenter", () => {
					hovered = { box: openBox, item: item };
					showCard(item, openBox, itemHint(item));
				});
				tile.addEventListener("mouseleave", () => {
					if (hovered && hovered.item === item) hovered = null;
				});
				tile.addEventListener("mousedown", (ev) => {
					if (ev.button === 0 && !item.equipped) send(`equip ${openBox} ${item.formID} ${item.listIndex}`);
					else if (ev.button === 2 && canUnequip(item)) send(`unequip ${openBox} ${item.formID} ${item.listIndex}`);
				});
				tile.addEventListener("contextmenu", (ev) => ev.preventDefault());
				gridCells.appendChild(tile);
			}
		}
		const more = $(".grid-more", grid);
		more.textContent = rowsAll > visible ? `Scroll for more (${gridScroll + 1}-${gridScroll + visible} of ${rowsAll} rows)` : "";
		more.classList.toggle("hidden", rowsAll <= visible);

		// beside the box, away from the character, kept between the header and footer
		grid.classList.remove("hidden");
		const w = grid.offsetWidth;
		const h = grid.offsetHeight;
		const minTop = 70 * s;
		const maxTop = window.innerHeight - 50 * s - h;
		let left = box.left ? r.left - 140 * s - w : r.left + r.width + 140 * s;
		if (box.left && left < 4) left = r.left - 10 * s - w; // no room past the label
		if (!box.left && left + w > window.innerWidth - 4) left = r.left + r.width + 10 * s;
		left = Math.max(4, Math.min(left, window.innerWidth - w - 4));
		const top = Math.max(minTop, Math.min(r.top - 34 * s, maxTop));
		grid.style.left = left + "px";
		grid.style.top = top + "px";
	}

	grid.addEventListener("mouseenter", () => {
		overGrid = true;
		clearTimeout(closeTimer);
	});
	grid.addEventListener("mouseleave", () => {
		overGrid = false;
		scheduleClose();
	});

	// ---- the card: on the character's side of the column, so it doesn't cover the grid

	function cardKey(formID, listIndex) {
		return formID + ":" + listIndex;
	}

	const asked = new Set(); // cards asked for since the last state, so each is asked once

	function askCard(formID, listIndex) {
		const key = cardKey(formID, listIndex);
		if (cards.has(key) || asked.has(key)) return;
		asked.add(key);
		send(`card ${formID} ${listIndex}`);
	}

	function showCard(item, box, hint) {
		if (pinned) return; // R holds it
		cardFor = { formID: item.formID, listIndex: item.listIndex, box: box, hint: hint, item: item };
		askCard(item.formID, item.listIndex);
		renderCard();
	}

	function hideCard() {
		pinned = false;
		cardFor = null;
		card.classList.add("hidden");
	}

	const BARS = { Damage: 30, Armor: 60 };

	// the box's equipped copy's card, to compare a grid item's damage or armour with; null if it's the equipped one
	function compareCard() {
		if (!cardFor || !state) return null;
		const box = state.boxes[cardFor.box];
		if (!box || !box.name) return null;
		if (box.formID === cardFor.formID && box.listIndex === cardFor.listIndex) return null;
		askCard(box.formID, box.listIndex);
		return cards.get(cardKey(box.formID, box.listIndex)) || null;
	}

	function renderCard() {
		if (!cardFor || !state) return;
		const item = cardFor.item;
		const data = cards.get(cardKey(cardFor.formID, cardFor.listIndex));
		const tier = tierOf(data ? data.tier : item.tier);
		const quality = data ? data.quality : item.quality || 0;
		const enchanted = data ? data.enchanted : !!item.enchanted;
		card.className = "r" + tier + (pinned ? " pinned" : "");
		card.textContent = "";

		const head = el("div", "head");
		if (state.layout.showIcons && item.icon) {
			const img = el("img");
			img.src = iconUrl(item.icon);
			img.onerror = () => img.remove();
			head.appendChild(img);
		}
		const words = el("div", "words");
		words.appendChild(el("div", "title", data ? data.name || item.name : item.name));
		const type = el("div", "type");
		type.appendChild(el("span", "", data ? data.type || "" : ""));
		type.appendChild(el("span", "", rarityText({ tier, quality })));
		words.appendChild(type);
		head.appendChild(words);
		card.appendChild(head);

		const body = el("div", "body");
		if (quality > 0 || enchanted) {
			const line = el("div", "quality");
			// "Quality", so its Legendary isn't read as the rarity's
			line.appendChild(el("span", "", quality > 0 ? `Quality: ${data ? data.qualityName : ""} (${ROMAN[Math.min(6, quality)]})` : "Unimproved"));
			if (enchanted) {
				const word = el("span", "ench-word");
				word.innerHTML = ENCH;
				word.appendChild(document.createTextNode("Enchanted"));
				line.appendChild(word);
			}
			body.appendChild(line);
		}
		if (data) {
			const against = compareCard();
			for (const [label, value] of data.stats) {
				const delta = against && against.statLabel && against.statLabel === data.statLabel && label === data.statLabel
					? Math.round(data.statValue - against.statValue) : null;
				const row = el("div", "stat" + (delta !== null ? " compared" : ""));
				row.appendChild(el("span", "", label));
				const bar = el("div", BARS[label] ? "bar" : "");
				if (BARS[label]) {
					const fill = el("i");
					fill.style.width = Math.min(100, (parseFloat(value) / BARS[label]) * 100) + "%";
					bar.appendChild(fill);
				}
				row.appendChild(bar);
				row.appendChild(el("b", "", value));
				if (delta !== null) {
					// beside the equipped one: better, worse, or the same
					const cls = delta > 0 ? "up" : delta < 0 ? "down" : "same";
					row.appendChild(el("span", "delta " + cls, delta > 0 ? `\u25B2${delta}` : delta < 0 ? `\u25BC${-delta}` : "="));
				}
				body.appendChild(row);
			}
			for (const effect of data.effects) {
				const perk = el("div", "perk");
				perk.appendChild(el("div", "glyph"));
				perk.appendChild(el("div", "", effect));
				body.appendChild(perk);
			}
			if (data.description) body.appendChild(el("div", "desc", data.description));
		} else {
			body.appendChild(el("div", "hintline", "..."));
		}
		const hint = pinned ? "Held. R to let go" : cardFor.hint;
		if (hint) body.appendChild(el("div", "hintline", hint));
		card.appendChild(body);

		card.classList.remove("hidden");
		const s = scale();
		const r = boxRect(cardFor.box);
		const left = state.boxes[cardFor.box].left;
		const w = card.offsetWidth;
		const h = card.offsetHeight;
		let x = left ? r.left + r.width + 18 * s : r.left - 18 * s - w;
		x = Math.max(4, Math.min(x, window.innerWidth - w - 4));
		const y = Math.max(70 * s, Math.min(r.top - 10 * s, window.innerHeight - 50 * s - h));
		card.style.left = x + "px";
		card.style.top = y + "px";
	}

	// ---- keys: E equips, F favourites, R holds the card, Tab closes (Esc closes through Magelight)

	function hoveredTarget() {
		if (!hovered || !state) return null;
		const box = state.boxes[hovered.box];
		if (!box) return null;
		if (hovered.item) return { box: hovered.box, item: hovered.item };
		const c = boxCandidate(box);
		return c ? { box: hovered.box, item: c, own: true } : null;
	}

	function equipHovered() {
		const t = hoveredTarget();
		if (!t) return;
		if (!t.own && !t.item.equipped) {
			send(`equip ${t.box} ${t.item.formID} ${t.item.listIndex}`);
		}
	}

	function favoriteHovered() {
		const t = hoveredTarget();
		if (t) send(`favorite ${t.box} ${t.item.formID} ${t.item.listIndex}`);
	}

	function togglePin() {
		if (pinned) {
			pinned = false;
			if (!hovered) hideCard();
			else renderCard();
		} else if (cardFor && !card.classList.contains("hidden")) {
			pinned = true;
			renderCard();
		}
	}

	window.addEventListener("keydown", (ev) => {
		if (ev.repeat) return;
		const key = ev.key.toLowerCase();
		if (key === "tab") {
			ev.preventDefault();
			send("close");
		} else if (key === "e") {
			equipHovered();
		} else if (key === "f") {
			favoriteHovered();
		} else if (key === "r") {
			togglePin();
		}
	});

	// ---- the wheel: scrolls the grid under the cursor, else zooms the camera

	window.addEventListener(
		"wheel",
		(ev) => {
			ev.preventDefault();
			const dir = ev.deltaY < 0 ? -1 : 1;
			if (overGrid && openBox >= 0) {
				hovered = null;
				if (!pinned) hideCard();
				gridScroll += dir;
				renderGrid();
			} else {
				wheelZoom(-dir);
			}
		},
		{ passive: false }
	);

	let lastZoom = 0;
	function wheelZoom(dir) {
		const now = performance.now();
		if (now - lastZoom < 40) return;
		lastZoom = now;
		send(`zoom ${dir > 0 ? 1 : -1}`);
	}

	window.addEventListener("contextmenu", (ev) => ev.preventDefault());
	window.addEventListener("resize", () => {
		if (state) {
			renderBoxes();
			renderGrid();
			renderCard();
		}
	});
	document.addEventListener("visibilitychange", () => {
		if (document.visibilityState !== "visible") {
			closeGrid();
			hideCard();
			cards.clear();
			asked.clear();
		}
	});

	// ---- from the plugin

	let acknowledged = null;
	function onState(text) {
		state = JSON.parse(text);
		if (acknowledged !== state.session) {
			pinned = false;
			hovered = null;
			overBox = -1;
			clearTimeout(closeTimer);
			if (tiles.length) closeGrid();
			hideCard();
		}
		if (tiles.length !== state.boxes.length) buildBoxes();
		cards.clear(); // an equip can change what a copy is
		asked.clear();
		// a hovered grid cell's item may have changed (equipped, favourited): find it again in the new state
		if (hovered && hovered.item) {
			const box = state.boxes[hovered.box];
			const again = box && box.items.find((it) => it.formID === hovered.item.formID && it.listIndex === hovered.item.listIndex);
			hovered = again ? { box: hovered.box, item: again } : null;
		}
		renderBoxes();
		if (openBox >= 0) renderGrid();
		if (acknowledged !== state.session) {
			acknowledged = state.session;
			if (ML) send("rendered " + state.session);
		}
		if (cardFor && !state.boxes[cardFor.box].items.some(it => it.formID === cardFor.formID && it.listIndex === cardFor.listIndex)) {
			pinned = false;
			hideCard();
		}
		if (cardFor) {
			askCard(cardFor.formID, cardFor.listIndex);
			renderCard();
		}
	}

	function onCard(text) {
		let data;
		try {
			data = JSON.parse(text);
		} catch (e) {
			console.error("ecm_card isn't JSON", e);
			return;
		}
		cards.set(cardKey(data.formID, data.listIndex), data);
		if (cardFor) renderCard(); // its own card, or the equipped one it's compared with
	}

	// the plugin's per-frame work rides on the page's frames while the page holds the input
	function frame() {
		if (document.visibilityState === "visible") send("frame");
		requestAnimationFrame(frame);
	}

	if (ML) {
		ML.on("ecm_state", (text) => {
			try {
				onState(text);
			} catch (error) {
				if (state) send("failed " + state.session);
				console.error("Inventory render failed", error);
			}
		});
		ML.on("ecm_card", onCard);
		send("ready");
		requestAnimationFrame(frame);
	} else {
		window.ECM_DEMO = { onState, onCard, screen }; // for a look in a browser: see demo.js
		const demo = document.createElement("script");
		demo.src = "demo.js";
		document.body.appendChild(demo);
	}
})();
