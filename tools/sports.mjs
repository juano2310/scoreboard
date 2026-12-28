// Prints the firmware's sports table as JSON, read out of the WebAssembly build.
import fs from 'fs';
const { instance } = await WebAssembly.instantiate(fs.readFileSync(process.argv[2]), {});
const x = instance.exports;
const str = (p) => { const m = new Uint8Array(x.memory.buffer); let s = ''; while (m[p]) s += String.fromCharCode(m[p++]); return s; };
x.sb_init();
const out = [];
for (let i = 0; i < x.sb_sport_count(); i++) out.push({ name: str(x.sb_sport_name(i)), group: str(x.sb_sport_group(i)), note: str(x.sb_sport_note(i)) });
console.log(JSON.stringify(out));
