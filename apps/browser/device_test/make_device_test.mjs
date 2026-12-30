// Writes the device test in both forms into build/device_test: a folder, and one file with everything in it.
//   node apps/browser/device_test/make_device_test.mjs [--check]
// With --check, Chrome or Edge opens both from the disk, and the script fails when something does not work there.
import { cpSync, mkdirSync, readFileSync, rmSync, writeFileSync } from "node:fs";
import { dirname, join } from "node:path";
import { fileURLToPath, pathToFileURL } from "node:url";
import { evaluateIn } from "./chrome.mjs";

const kFiles = ["index.html", "test.css", "data.js", "test.js", "media"];
const kTypes = { png: "image/png", mp4: "video/mp4" };

const here = dirname(fileURLToPath(import.meta.url));
const out = join(here, "../../../build/device_test");
const folder = join(out, "InstructorTest");
const oneFile = join(out, "InstructorTest.html");

const read = (name) => readFileSync(join(here, name), "utf8");

function asOneFile() {
    return read("index.html")
        .replace("<html ", '<html data-one-file="yes" ')
        .replace(/<link rel="stylesheet" href="([^"]+)">/, (_, name) => `<style>\n${read(name)}</style>`)
        .replace(/<script src="([^"]+)"><\/script>/g, (_, name) => `<script>\n${read(name)}</script>`)
        .replace(
            /src="(media\/[^"]+\.(\w+))"/g,
            (_, name, ending) => `src="data:${kTypes[ending]};base64,${readFileSync(join(here, name)).toString("base64")}"`,
        );
}

/// Waits for the results of the page. Those that need a finger or an ear stay open.
const kResults = `new Promise((resolve) => {
    const timer = setInterval(() => {
        if (window.testResults) {
            clearInterval(timer);
            resolve(window.testResults);
        }
    }, 100);
    setTimeout(() => resolve(null), 40000);
})`;

async function check(path) {
    const results = await evaluateIn(pathToFileURL(path).href, kResults);
    console.log(path);
    if (!results) {
        console.log("  no results");
        return false;
    }
    let good = true;
    for (const [name, result] of Object.entries(results)) {
        const isSpeed = name.startsWith("3D with"); // Says nothing here, because there may be no graphics card.
        good &&= result.good !== false || isSpeed;
        console.log(`  ${result.good === false ? "NO " : result.good ? "yes" : "-  "} ${name}: ${result.text}`);
    }
    return good;
}

rmSync(out, { recursive: true, force: true });
mkdirSync(folder, { recursive: true });
for (const name of kFiles) {
    cpSync(join(here, name), join(folder, name), { recursive: true });
}
writeFileSync(oneFile, asOneFile());
console.log(`Written to ${out}`);

if (process.argv.includes("--check")) {
    const isFolderGood = await check(join(folder, "index.html"));
    const isFileGood = await check(oneFile);
    process.exitCode = isFolderGood && isFileGood ? 0 : 1;
}
