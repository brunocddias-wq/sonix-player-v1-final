// Headless driver for the native TempoTec V1 emulator (sonix_player_web).
//
// It plays the role server.mjs plays for the browser: it owns the Unix socket
// the firmware connects to, receives the RGB565 frames it draws, and sends
// touch / button commands back. Nothing here is a mock of the firmware: every
// picture written comes from the real LVGL framebuffer of the real player.
import { spawn } from "node:child_process";
import fs from "node:fs";
import net from "node:net";
import os from "node:os";
import path from "node:path";
import zlib from "node:zlib";
import { fileURLToPath } from "node:url";

const here = path.dirname(fileURLToPath(import.meta.url));
export const REPO_ROOT = path.resolve(here, "..", "..", "..");
export const PLAYER_BIN = path.join(REPO_ROOT, "sonix-player", "sonix_player_web");
export const ASSETS_DIR = path.join(REPO_ROOT, "sonix-packer", "assets", "V1");

const sleep = (ms) => new Promise((r) => setTimeout(r, ms));

function crc32(buf) {
	let c;
	const table = crc32.table || (crc32.table = Array.from({ length: 256 }, (_, n) => {
		c = n;
		for (let k = 0; k < 8; k++) c = c & 1 ? 0xedb88320 ^ (c >>> 1) : c >>> 1;
		return c >>> 0;
	}));
	let crc = 0xffffffff;
	for (const b of buf) crc = table[(crc ^ b) & 255] ^ (crc >>> 8);
	return (crc ^ 0xffffffff) >>> 0;
}

export function encodePng(width, height, rgb) {
	const raw = Buffer.alloc((width * 3 + 1) * height);
	for (let y = 0; y < height; y++) {
		raw[y * (width * 3 + 1)] = 0;
		rgb.copy(raw, y * (width * 3 + 1) + 1, y * width * 3, (y + 1) * width * 3);
	}
	const chunk = (type, data) => {
		const len = Buffer.alloc(4);
		len.writeUInt32BE(data.length);
		const body = Buffer.concat([Buffer.from(type), data]);
		const crc = Buffer.alloc(4);
		crc.writeUInt32BE(crc32(body));
		return Buffer.concat([len, body, crc]);
	};
	const ihdr = Buffer.alloc(13);
	ihdr.writeUInt32BE(width, 0);
	ihdr.writeUInt32BE(height, 4);
	ihdr[8] = 8;
	ihdr[9] = 2;
	return Buffer.concat([
		Buffer.from([0x89, 0x50, 0x4e, 0x47, 0x0d, 0x0a, 0x1a, 0x0a]),
		chunk("IHDR", ihdr),
		chunk("IDAT", zlib.deflateSync(raw, { level: 9 })),
		chunk("IEND", Buffer.alloc(0)),
	]);
}

export function rgb565ToRgb(px, width, height) {
	const out = Buffer.alloc(width * height * 3);
	for (let i = 0; i < width * height; i++) {
		const v = px.readUInt16LE(i * 2);
		const r = (v >> 11) & 31, g = (v >> 5) & 63, b = v & 31;
		out[i * 3] = (r << 3) | (r >> 2);
		out[i * 3 + 1] = (g << 2) | (g >> 4);
		out[i * 3 + 2] = (b << 3) | (b >> 2);
	}
	return out;
}

// ini: object of { section: { key: value } }; sd: optional extra files { relpath: Buffer|string }
// A short mono WAV with a RIFF LIST/INFO tag block, enough for the library
// scanner to index a few albums so Music and Streaming show their real pages.
export function tinyWav({ title, artist, album, genre, year, seconds = 1 }) {
	const rate = 8000, n = rate * seconds;
	const data = Buffer.alloc(n * 2);
	for (let i = 0; i < n; i++) data.writeInt16LE(Math.round(Math.sin(i / 9) * 3000), i * 2);
	const tag = (id, v) => {
		const b = Buffer.from(v + "\0");
		const pad = b.length % 2 ? Buffer.from([0]) : Buffer.alloc(0);
		const h = Buffer.alloc(8);
		h.write(id, 0);
		h.writeUInt32LE(b.length, 4);
		return Buffer.concat([h, b, pad]);
	};
	const info = Buffer.concat([Buffer.from("INFO"), tag("INAM", title), tag("IART", artist), tag("IPRD", album), tag("IGNR", genre), tag("ICRD", String(year))]);
	const list = Buffer.concat([Buffer.from("LIST"), Buffer.alloc(4), info]);
	list.writeUInt32LE(info.length, 4);
	const fmt = Buffer.alloc(24);
	fmt.write("fmt ", 0);
	fmt.writeUInt32LE(16, 4);
	fmt.writeUInt16LE(1, 8);
	fmt.writeUInt16LE(1, 10);
	fmt.writeUInt32LE(rate, 12);
	fmt.writeUInt32LE(rate * 2, 16);
	fmt.writeUInt16LE(2, 20);
	fmt.writeUInt16LE(16, 22);
	const dh = Buffer.alloc(8);
	dh.write("data", 0);
	dh.writeUInt32LE(data.length, 4);
	const body = Buffer.concat([Buffer.from("WAVE"), fmt, list, dh, data]);
	const head = Buffer.alloc(8);
	head.write("RIFF", 0);
	head.writeUInt32LE(body.length, 4);
	return Buffer.concat([head, body]);
}

export const DEMO_LIBRARY = {
	"Music/Aurora Lab/Night Signals/01 Signal One.wav": tinyWav({ title: "Signal One", artist: "Aurora Lab", album: "Night Signals", genre: "Electronic", year: 2024 }),
	"Music/Aurora Lab/Night Signals/02 Signal Two.wav": tinyWav({ title: "Signal Two", artist: "Aurora Lab", album: "Night Signals", genre: "Electronic", year: 2024 }),
	"Music/Blue Harbor/Tides/01 Low Tide.wav": tinyWav({ title: "Low Tide", artist: "Blue Harbor", album: "Tides", genre: "Ambient", year: 2021 }),
};

export class Emulator {
	constructor({ ini, sd = {}, workdir }) {
		this.workdir = workdir || fs.mkdtempSync(path.join(os.tmpdir(), "sonix-cap-"));
		this.ini = ini;
		this.sd = sd;
		this.frame = null;
		this.width = 240;
		this.height = 320;
		this.frames = 0;
		this.log = [];
	}

	async start() {
		const sdDir = path.join(this.workdir, "sd");
		const cfgDir = path.join(this.workdir, "config");
		const sys = path.join(this.workdir, "sysfs");
		for (const d of [sdDir, cfgDir, sys, path.join(sdDir, "Music"), path.join(sdDir, "Notes")]) {
			fs.mkdirSync(d, { recursive: true });
		}
		fs.writeFileSync(path.join(sys, "capacity"), "82\n");
		fs.writeFileSync(path.join(sys, "status"), "Discharging\n");
		for (const [rel, data] of Object.entries(this.sd)) {
			const full = path.join(sdDir, rel);
			fs.mkdirSync(path.dirname(full), { recursive: true });
			fs.writeFileSync(full, data);
		}
		const lines = [];
		for (const [section, kv] of Object.entries(this.ini)) {
			lines.push(`[${section}]`);
			for (const [k, v] of Object.entries(kv)) lines.push(`${k} = ${v}`);
			lines.push("");
		}
		const cfgFile = path.join(cfgDir, "device_config.ini");
		fs.writeFileSync(cfgFile, lines.join("\n"));
		this.cfgFile = cfgFile;

		const sock = path.join(this.workdir, "emu.sock");
		this.server = net.createServer((conn) => this.onConn(conn));
		await new Promise((r) => this.server.listen(sock, r));
		this.proc = spawn(PLAYER_BIN, [], {
			cwd: ASSETS_DIR,
			env: {
				...process.env,
				SONIX_WEB_EMU_SOCK: sock,
				SONIX_PANEL: "v1",
				SONIX_SD_ROOT: sdDir,
				SONIX_CONFIG: cfgFile,
				SONIX_EBOOK_CONFIG: path.join(cfgDir, "ebook_config.ini"),
				SONIX_BATTERY_CAPACITY: path.join(sys, "capacity"),
				SONIX_BATTERY_STATUS: path.join(sys, "status"),
				SONIX_NO_SYSSERVER: "1",
				TZ: "UTC",
			},
			stdio: ["ignore", "pipe", "pipe"],
		});
		for (const s of [this.proc.stdout, this.proc.stderr]) {
			s.on("data", (d) => this.log.push(d.toString()));
		}
		this.exited = new Promise((r) => this.proc.on("exit", (c, sig) => { this.exitInfo = { c, sig }; r(); }));
		await this.waitFrames(3, 20000);
		await this.settle();
	}

	onConn(conn) {
		this.conn = conn;
		let rx = Buffer.alloc(0);
		conn.on("data", (chunk) => {
			rx = rx.length ? Buffer.concat([rx, chunk]) : chunk;
			while (rx.length >= 5) {
				const type = rx[0];
				const len = rx.readUInt32BE(1);
				if (rx.length < 5 + len) break;
				const payload = rx.subarray(5, 5 + len);
				rx = rx.subarray(5 + len);
				if (type === 1 && payload.length >= 4) {
					this.width = payload.readUInt16BE(0);
					this.height = payload.readUInt16BE(2);
					this.frame = Buffer.from(payload.subarray(4));
					this.frames++;
				}
			}
		});
		conn.on("error", () => {});
	}

	send(line) { if (this.conn && !this.conn.destroyed) this.conn.write(line + "\n"); }

	async waitFrames(n, timeout = 5000) {
		const target = this.frames + n;
		const t0 = Date.now();
		while (this.frames < target) {
			if (Date.now() - t0 > timeout) throw new Error("timeout waiting for frames\n" + this.log.join("").slice(-2000));
			await sleep(20);
		}
	}

	// Index DEMO_LIBRARY through the real first-run scan dialog.
	async scanLibrary() {
		await this.tap(60, 80); // Music: the empty state
		await this.settle(800);
		await this.tap(120, 257); // its Scan button opens the folder dialog
		await this.settle(1200);
		await this.tap(174, 271, 200); // Scan
		// The scan and the Smart Mix index take a while: wait for the result
		// page, whose wide OK button is the only blue at this spot.
		const t0 = Date.now();
		await this.settle(3000);
		while (Date.now() - t0 < 150000) {
			await this.settle(1000);
			const [r, g, b] = this.pixel(60, 281);
			if (b > 150 && r < 90) break;
		}
		await this.tap(120, 281); // OK on the result page
		await this.settle(1000);
		await this.swipeRight(); // back to the home menu
		await this.settle(800);
	}

	// Let animations and deferred layout finish.
	async settle(ms = 700) { await sleep(ms); }

	async tap(x, y, hold = 90) {
		this.send(`P ${x} ${y} 1`);
		await sleep(hold);
		this.send(`P ${x} ${y} 0`);
		await this.settle(550);
	}

	async swipeRight() { // the switcher's swipe-back gesture
		for (const x of [4, 40, 80, 120, 160, 200]) { this.send(`P ${x} 160 1`); await sleep(30); }
		this.send("P 220 160 0");
		await this.settle(700);
	}

	async drag(x, y0, y1, steps = 8) {
		this.send(`P ${x} ${y0} 1`);
		await sleep(40);
		for (let i = 1; i <= steps; i++) {
			this.send(`P ${x} ${Math.round(y0 + ((y1 - y0) * i) / steps)} 1`);
			await sleep(30);
		}
		this.send(`P ${x} ${y1} 0`);
		await this.settle(600);
	}

	pixel(x, y) {
		const v = this.frame.readUInt16LE((y * this.width + x) * 2);
		return [((v >> 11) & 31) << 3, ((v >> 5) & 63) << 2, (v & 31) << 3];
	}

	rgb() { return rgb565ToRgb(this.frame, this.width, this.height); }
	png() { return encodePng(this.width, this.height, this.rgb()); }
	save(file) { fs.mkdirSync(path.dirname(file), { recursive: true }); fs.writeFileSync(file, this.png()); }

	async stop() {
		try { this.proc.kill("SIGTERM"); } catch {}
		await Promise.race([this.exited, sleep(1500)]);
		try { this.proc.kill("SIGKILL"); } catch {}
		this.server.close();
	}
}
