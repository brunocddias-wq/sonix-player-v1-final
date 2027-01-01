// Captures the screenshot matrix (1.9.5: also the Aparência pages) from the real firmware binary.
// Usage: node matrix.mjs <outDir>   (needs `make web-emu` in sonix-player/)
import fs from "node:fs";
import path from "node:path";
import os from "node:os";
import { Emulator, DEMO_LIBRARY, encodePng } from "./harness.mjs";

const out = process.argv[2] || "screenshots/1.9.5";
const extraUi = process.argv[3] || ""; // e.g. layout_mode=2,card_shape=3 for combination audits
const looks = [
	["dark", "dark", 0], ["light", "light", 0], ["tokyo-night", "tokyo-night", 0],
	["amber-on-black", "amber-on-black", 0], ["oled", "oled", 0], ["liquid-glass", "liquid-glass", 0],
	["custom", "custom", 0],
	["orbit", "liquid-glass", 1], ["prisma", "liquid-glass", 2], ["mono", "amber-on-black", 3],
	["slate", "oled", 4], ["pearl", "dark", 5], ["studio", "tokyo-night", 6], ["graphite", "dark", 7],
];
const langs = [["pt", "Português BR"], ["en", "English"]];
const sizes = [["grande", "true"], ["compacto", "false"]];
const pages = [["home", "home"], ["musica", "music"], ["streaming", "streaming"], ["audiobooks", "audiobooks"], ["dac", "dac"], ["mais", "more"], ["config", "settings"]];
const TPL = path.join(os.tmpdir(), "sonix-lib-template");

// One real first-run scan of DEMO_LIBRARY; every capture run starts from a copy of its SD card.
async function ensureTemplate() {
	if (fs.existsSync(path.join(TPL, "sd", "Music"))) return;
	const emu = new Emulator({ ini: { ui: { theme: "dark", language: "English" } }, sd: DEMO_LIBRARY, workdir: TPL });
	await emu.start();
	emu.send("N home"); await emu.settle(1200);
	await emu.scanLibrary();
	await emu.stop();
}
const sleep = (ms) => new Promise((r) => setTimeout(r, ms));

function sheet(tiles, cols) {
	const W = 240, H = 320, rows = Math.ceil(tiles.length / cols);
	const w = cols * W, buf = Buffer.alloc(w * rows * H * 3, 20);
	tiles.forEach((t, i) => {
		const ox = (i % cols) * W, oy = Math.floor(i / cols) * H;
		for (let y = 0; y < H; y++) t.copy(buf, ((oy + y) * w + ox) * 3, y * W * 3, (y + 1) * W * 3);
	});
	return encodePng(w, rows * H, buf);
}

async function one([name, theme, style], [, lang], [, large]) {
	const tiles = [];
	const workdir = fs.mkdtempSync(path.join(os.tmpdir(), "sonix-cap-"));
	fs.cpSync(path.join(TPL, "sd"), path.join(workdir, "sd"), { recursive: true });
	const ui = { theme, home_style: style, large_menu: large, language: lang };
	for (const kv of extraUi.split(",").filter(Boolean)) { const [k, v] = kv.split("="); ui[k] = v; }
	const emu = new Emulator({ workdir, ini: { ui } });
	await emu.start();
	for (const [, nav] of pages) {
		emu.send(`N ${nav}`); await emu.settle(1200);
		tiles.push(emu.rgb());
		if (nav === "more") { await emu.drag(120, 280, 40, 10); tiles.push(emu.rgb()); }
	}
	// Aparência: hub, the single theme list, and the advanced page at three offsets.
	emu.send("N appearance"); await emu.settle(1000);
	tiles.push(emu.rgb());
	await emu.tap(120, 120); await emu.settle(900); tiles.push(emu.rgb());
	for (const y of [0, 560, 1120]) {
		emu.send("N appearance"); await emu.settle(700);
		await emu.tap(120, 270); await emu.settle(900);
		emu.send(`N scroll:${y}`); await emu.settle(500);
		tiles.push(emu.rgb());
	}
	await emu.stop();
	return tiles;
}

fs.mkdirSync(out, { recursive: true });
await ensureTemplate();
const jobs = [];
for (const look of looks) jobs.push(look);
const conc = 3; let idx = 0;
async function worker() {
	while (idx < jobs.length) {
		const look = jobs[idx++];
		const tiles = [];
		for (const l of langs) for (const s of sizes) {
			try { tiles.push(...await one(look, l, s)); } catch (e) { console.error(look[0], l[0], s[0], e.message.slice(0, 200)); }
		}
		fs.writeFileSync(path.join(out, `${look[0]}.png`), sheet(tiles, tiles.length / 4));
		console.log("ok", look[0], tiles.length);
	}
}
await Promise.all(Array.from({ length: conc }, worker));
