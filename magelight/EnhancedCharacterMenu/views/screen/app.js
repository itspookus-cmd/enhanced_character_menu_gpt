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
	const POWER_BOX = 0; // the diamond. powers and shouts can't be taken off, only swapped
	const DEFAULT_PICK = 1; // the right hand's box is picked while the cursor is elsewhere, as in the mockup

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
		"Power": svg('<path d="M12 2.5c1.6 4.4 6.5 6 6.5 11.3a6.5 6.5 0 0 1-13 0c0-3.4 2.4-5.4 3.4-8 .9 2.2 1.8 3.4 3.1 3.6.2-2.1-.2-4.6 0-6.9z"/>'),
		"Right Hand": svg('<path d="M20 4 9.8 14.2M7.2 11.6l5.2 5.2M8.4 15.6 4 20"/><path d="M20 4l-.6 3.4L10.6 16"/>'),
		"Bow": svg('<path d="M6 3c10.5 3 10.5 15 0 18"/><path d="M6 3v18" stroke-width="1"/><path d="M3 12h15m0 0-3-2.5M18 12l-3 2.5"/>'),
		"Ammo": svg('<path d="M5 19 18 6m0 0-4.6.4M18 6l-.4 4.6M5 19l-.6-2.8M5 19l2.8.6"/><path d="M9 21 20 10m0 0-3.6.3M20 10l-.3 3.6" opacity=".7"/>'),
		"Dagger": svg('<path d="M18.5 4 12 13.2l-1.2-1.2L18.5 4z"/><path d="M8.6 12.2l3.2 3.2M10.2 13.8 5 19"/>'),
		"Left Hand": svg('<path d="M12 3.5a8.5 8.5 0 1 0 8.5 8.5 5.6 5.6 0 1 1-5.6-5.6 2.8 2.8 0 1 0 2.8 2.8"/>'),
		"Head": svg('<path d="M4.5 16C4.5 8.6 8 4.5 12 4.5s7.5 4.1 7.5 11.5V19h-4.6v-5.2H9.1V19H4.5z"/><path d="M12 4.5v9.3"/>'),
		"Chest": svg('<path d="M8.4 3.5 4.5 6.3v5.9h2.8V20.5h9.4v-8.3h2.8V6.3l-3.9-2.8c-.9 1.9-6.3 1.9-7.2 0z"/><path d="M12 7.5v13"/>'),
		"Hands": svg('<path d="M8 20.5v-7.2L6 10.6V6.2a1 1 0 0 1 2 0v3.3V4.4a1 1 0 0 1 2 0v5V3.6a1 1 0 0 1 2 0v5.8V4.6a1 1 0 0 1 2 0v5.9l1.6-1.8a1.1 1.1 0 0 1 1.6 1.5L15.8 14v6.5z"/>'),
		"Feet": svg('<path d="M8 3.5h6V14l5.3 2.1c.8.3 1.2 1 1.2 1.8v2.6h-14V14L8 12z"/><path d="M6.5 17.5h14"/>'),
		"Amulet": svg('<path d="M5 3c1 6 4 9.5 7 10.5 3-1 6-4.5 7-10.5"/><path d="M12 13.5 15.2 17 12 21l-3.2-4z"/>'),
		"Ring": svg('<circle cx="12" cy="14.5" r="6"/><path d="M9.3 6.4 12 3.5l2.7 2.9L12 8.8z"/>'),
	};
	const STAR = '<svg viewBox="0 0 24 24"><path fill="currentColor" d="M12 2.5l2.9 6.2 6.8.8-5 4.6 1.3 6.7L12 17.5l-6 3.3 1.3-6.7-5-4.6 6.8-.8z"/></svg>';

	const screen = $("#screen");
	const boxesRoot = $("#boxes");
	const focus = $("#focus");
	const grid = $("#grid");
	const gridCells = $(".grid-cells", grid);
	const card = $("#card");
	const stats = $("#stats");
	const banner = $("#banner");

	let state = null;
	const tiles = []; // one per box: { tile, label, halo }
	let openBox = -1; // the box whose grid shows
	let gridScroll = 0; // rows scrolled
	let overBox = -1; // the box under the cursor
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

	// a box's square on screen. the power's square is the diamond's before it's turned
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
		if (index === POWER_BOX) {
			// bigger than a box and raised a little, as in the mockup: its points reach past the row
			const side = size * 0.96;
			return { left: cx - side / 2, top: top + (size - side) / 2 - 10 * s, width: side, height: side };
		}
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

	// ---- a tile's look: the item on its tier's colour, its name until there's a picture, or the empty slot's glyph

	function fillTile(tile, item, opts) {
		tile.textContent = "";
		tile.className = "tile" + (opts.diamond ? " diamond" : "");
		if (opts.unavailable) tile.classList.add("unavailable");
		if (!item) {
			if (opts.glyph) tile.insertAdjacentHTML("beforeend", `<div class="glyph">${opts.glyph}</div>`);
			return;
		}
		tile.classList.add("filled", "t" + (item.tier || 0));
		if (state.layout.showIcons && item.icon) {
			const img = el("img", "icon");
			img.src = iconUrl(item.icon);
			img.onerror = () => {
				img.remove();
				addName(tile, item.name);
			};
			tile.appendChild(img);
		} else {
			addName(tile, item.name);
		}
		if (opts.glyph) tile.insertAdjacentHTML("beforeend", `<div class="glyph">${opts.glyph}</div>`);
		if (opts.kind) tile.appendChild(el("div", "kind", opts.kind));
		if (opts.count > 1) tile.appendChild(el("div", "count", String(opts.count)));
		if (opts.favorite) tile.insertAdjacentHTML("beforeend", `<div class="fav">${STAR}</div>`);
		if (opts.held) tile.appendChild(el("div", "held"));
		if (opts.stowed) tile.classList.add("stowed");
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
		return box.items.find((it) => it.formID === box.formID && it.listIndex === box.listIndex) || box.items.find((it) => it.formID === box.formID) || null;
	}

	function equippedItem(box) {
		if (!box.name) return null;
		const c = boxCandidate(box);
		return { name: box.name, tier: box.tier, icon: box.icon, formID: box.formID, listIndex: box.listIndex, favorite: !!(c && c.favorite) };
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
			label.append(el("div", "item"), el("div", "slot"), el("div", "more"));
			let halo = null;
			if (i === POWER_BOX) {
				halo = el("div", "halo");
				boxesRoot.appendChild(halo);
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
			tiles.push({ tile, label, halo });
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
			const item = box.available ? equippedItem(box) : null;
			fillTile(t.tile, item, {
				glyph: GLYPHS[box.label] || "",
				diamond: i === POWER_BOX,
				unavailable: !box.available,
				favorite: item && item.favorite,
				count: box.label === "Ammo" ? box.count : 0,
				held: box.quick && item && box.inHand,
				stowed: box.quick && item && !box.inHand,
			});
			if (openBox === i) t.tile.classList.add("open");

			if (t.halo) {
				const d = L.boxSize * s * 1.86;
				place(t.halo, { left: r.left + r.width / 2 - d / 2, top: r.top + r.height / 2 - d / 2, width: d, height: d });
			}

			// the slot's name outside the column, centred on its box
			// the power has no label of its own, only its name while it's picked
			const showLabel = L.showLabels && (i !== POWER_BOX || pickedBox() === POWER_BOX);
			t.label.classList.toggle("hidden", !showLabel);
			$(".item", t.label).textContent = box.name || "";
			$(".slot", t.label).textContent = box.available ? box.label : box.note || box.label;
			const n = box.available ? othersCount(box) : 0;
			const more = $(".more", t.label);
			more.textContent = n > 0 ? `+${n} more` : "";
			more.classList.toggle("hidden", !L.showCounts || n === 0);
			t.label.style.top = r.top + "px";
			t.label.style.height = r.height + "px";
			const reach = i === POWER_BOX ? r.width * 0.21 : 0; // the turned diamond's points
			if (box.left) {
				t.label.style.left = "";
				t.label.style.right = window.innerWidth - r.left + 16 * s + reach + "px";
			} else {
				t.label.style.right = "";
				t.label.style.left = r.left + r.width + 16 * s + "px";
			}
		});
		renderPick();
		renderSurround();
	}

	// the picked box: the one under the cursor or whose grid shows, else the right hand. gold corners and its item's name
	function pickedBox() {
		if (overBox >= 0) return overBox;
		if (openBox >= 0) return openBox;
		return state && state.boxes[DEFAULT_PICK] && state.boxes[DEFAULT_PICK].name ? DEFAULT_PICK : -1;
	}

	function renderPick() {
		if (!state) return;
		const p = pickedBox();
		tiles.forEach((t, i) => {
			t.label.classList.toggle("picked", i === p && !!state.boxes[i].name);
			if (i === POWER_BOX) t.label.classList.toggle("hidden", !state.layout.showLabels || p !== POWER_BOX);
		});
		if (p < 0 || p === POWER_BOX) {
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
		const box = state.boxes[i];
		if (i === POWER_BOX) return "";
		if (box.quick) return box.inHand ? "In hand. Right-click to put it away" : "Click or E to take it in hand";
		return "Right-click to take it off";
	}

	function onBoxEnter(i) {
		overBox = i;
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

	// a quick-swap box's weapon is taken in hand by clicking it; any other box just shows its grid
	function clickBox(i) {
		const box = state.boxes[i];
		if (box.quick && box.available && box.name && !box.inHand) {
			send(`equip ${i} ${box.formID} ${box.listIndex}`);
		} else {
			openGrid(i);
		}
	}

	function unequipBox(i) {
		const box = state.boxes[i];
		if (i === POWER_BOX || !box.available || !box.name) return;
		if (box.quick && !box.inHand) return;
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
		let hint = item.equipped ? (canUnequip(item) ? "Equipped. Right-click to take it off" : "Equipped") : "Click or E to equip";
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

	function showCard(item, box, hint) {
		if (pinned) return; // R holds it
		cardFor = { formID: item.formID, listIndex: item.listIndex, box: box, hint: hint, item: item };
		const key = cardKey(item.formID, item.listIndex);
		if (!cards.has(key)) send(`card ${item.formID} ${item.listIndex}`);
		renderCard();
	}

	function hideCard() {
		pinned = false;
		cardFor = null;
		card.classList.add("hidden");
	}

	const BARS = { Damage: 30, Armor: 50 };

	function renderCard() {
		if (!cardFor || !state) return;
		const item = cardFor.item;
		const data = cards.get(cardKey(cardFor.formID, cardFor.listIndex));
		const tier = data ? data.tier : item.tier || 0;
		card.className = "t" + tier + (pinned ? " pinned" : "");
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
		type.appendChild(el("span", "", data ? data.tierName : ""));
		words.appendChild(type);
		head.appendChild(words);
		card.appendChild(head);

		const body = el("div", "body");
		if (data) {
			for (const [label, value] of data.stats) {
				const row = el("div", "stat");
				row.appendChild(el("span", "", label));
				const bar = el("div", BARS[label] ? "bar" : "");
				if (BARS[label]) {
					const fill = el("i");
					fill.style.width = Math.min(100, (parseFloat(value) / BARS[label]) * 100) + "%";
					bar.appendChild(fill);
				}
				row.appendChild(bar);
				row.appendChild(el("b", "", value));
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
		const box = state.boxes[t.box];
		if (t.own) {
			if (box.quick && !box.inHand) send(`equip ${t.box} ${box.formID} ${box.listIndex}`);
		} else if (!t.item.equipped) {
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
		}
	});

	// ---- from the plugin

	function onState(text) {
		try {
			state = JSON.parse(text);
		} catch (e) {
			console.error("ecm_state isn't JSON", e);
			return;
		}
		if (tiles.length !== state.boxes.length) buildBoxes();
		cards.clear(); // an equip can change what a copy is
		// a hovered grid cell's item may have changed (equipped, favourited): find it again in the new state
		if (hovered && hovered.item) {
			const box = state.boxes[hovered.box];
			const again = box && box.items.find((it) => it.formID === hovered.item.formID && it.listIndex === hovered.item.listIndex);
			hovered = again ? { box: hovered.box, item: again } : null;
		}
		renderBoxes();
		if (openBox >= 0) renderGrid();
		if (cardFor) {
			send(`card ${cardFor.formID} ${cardFor.listIndex}`);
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
		if (cardFor && cardFor.formID === data.formID && cardFor.listIndex === data.listIndex) renderCard();
	}

	// the plugin's per-frame work rides on the page's frames while the page holds the input
	function frame() {
		if (document.visibilityState === "visible") send("frame");
		requestAnimationFrame(frame);
	}

	if (ML) {
		ML.on("ecm_state", onState);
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
