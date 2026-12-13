// npm install --prefix build/icon-tools --ignore-scripts @resvg/resvg-js@2.6.2
const { Resvg } = require("../build/icon-tools/node_modules/@resvg/resvg-js");
const fs = require("node:fs");
const path = require("node:path");
const root = path.resolve(__dirname, "..");
const source = fs.readFileSync(path.join(root, "docs/logo-concepts/svg/D-corner.svg"));
const sizes = [16, 20, 24, 28, 32, 40, 48, 64, 96, 128, 256];
const directory = Buffer.alloc(6 + 16 * sizes.length);
directory.writeUInt16LE(1, 2);
directory.writeUInt16LE(sizes.length, 4);
let offset = directory.length;
const images = sizes.map((size, i) => {
  const png = new Resvg(source, { fitTo: { mode: "width", value: size } }).render().asPng();
  const p = 6 + i * 16;
  directory[p] = directory[p + 1] = size % 256;
  directory.writeUInt16LE(1, p + 4);
  directory.writeUInt16LE(32, p + 6);
  directory.writeUInt32LE(png.length, p + 8);
  directory.writeUInt32LE(offset, p + 12);
  offset += png.length;
  return png;
});
fs.mkdirSync(path.join(root, "src/resources"), { recursive: true });
fs.writeFileSync(path.join(root, "src/resources/XCaret.ico"), Buffer.concat([directory, ...images]));
