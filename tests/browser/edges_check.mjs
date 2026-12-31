// The viewer draws the edges and outlines of the parts. Compares a copy of the published sample with one without edges.
//   node tests/browser/edges_check.mjs <folder of the sample>
import { cp, mkdtemp, readFile, rm, writeFile } from "node:fs/promises";
import { tmpdir } from "node:os";
import { join } from "node:path";
import { pathToFileURL } from "node:url";
import { evaluateIn } from "../../apps/browser/device_test/chrome.mjs";

/// Runs in the page. Gives how many pixels of the whole model are nearly black, or -1 when it is not shown in 3D.
async function countDarkPixels() {
    const get = (id) => document.getElementById(id);
    const wait = (time) => new Promise((r) => setTimeout(r, time));
    for (let i = 0; i < 100 && document.body.dataset.shows !== "3d"; ++i) {
        await wait(100);
    }
    if (document.body.dataset.shows !== "3d") {
        return -1;
    }
    get("steps").lastElementChild.click();
    await wait(1700); // Its parts have arrived then.
    get("canvas").focus();
    return new Promise((r) => {
        document.body.dispatchEvent(new KeyboardEvent("keydown", { key: "Home", bubbles: true }));
        requestAnimationFrame(() => {
            const { width, height } = get("canvas");
            const copy = new OffscreenCanvas(width, height).getContext("2d");
            copy.fillStyle = "white"; // The canvas has no background of its own.
            copy.fillRect(0, 0, width, height);
            copy.drawImage(get("canvas"), 0, 0);
            const { data } = copy.getImageData(0, 0, width, height);
            let count = 0;
            for (let i = 0; i < data.length; i += 4) {
                count += Math.max(data[i], data[i + 1], data[i + 2]) < 70 ? 1 : 0;
            }
            r(count);
        });
    });
}

const folder = await mkdtemp(join(tmpdir(), "instructor-edges-"));
try {
    await cp(process.argv[2], folder, { recursive: true });
    const page = pathToFileURL(join(folder, "index.html")).href;
    const withEdges = await evaluateIn(page, `(${countDarkPixels})()`);
    // Pages from before Trial 10 have no edges, and must still work.
    const file = join(folder, "model.js");
    const text = await readFile(file, "utf8");
    await writeFile(file, text.replace(/"edges":\d+,?/g, ""));
    const without = await evaluateIn(page, `(${countDarkPixels})()`);
    const isGood = without >= 0 && withEdges > without + 300;
    console.log(`${isGood ? "All good" : "WRONG"}: ${withEdges} dark pixels with edges, and ${without} without`);
    process.exitCode = isGood ? 0 : 1;
} finally {
    await rm(folder, { recursive: true, force: true });
}
