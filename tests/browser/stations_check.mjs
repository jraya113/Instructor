// Divides the work of a published sample between two stations, and uses it like the operators there.
//   node tests/browser/stations_check.mjs <index.html in a published folder>
import { appendFileSync, cpSync, mkdtempSync, rmSync } from "node:fs";
import { tmpdir } from "node:os";
import { dirname, join, resolve } from "node:path";
import { pathToFileURL } from "node:url";
import { evaluateIn } from "../../apps/browser/device_test/chrome.mjs";

const kDivided = `
instruction.stations = [{ id: "a", name: "Station 1", places: [{ id: "l", name: "Left" }, { id: "r", name: "Right" }] }, { id: "b", name: "Station 2", places: [] }, { id: "c", name: "Station 3", places: [] }];
Object.assign(instruction.steps[0], { station: "a" });
Object.assign(instruction.steps[1], { station: "a", place: "l" });
Object.assign(instruction.steps[2], { station: "a", place: "r", after: [instruction.steps[1].id, "gone"] });
Object.assign(instruction.steps[3], { station: "b" });
`;

/// Runs in the page. Gives what is wrong.
function useIt() {
    const wrong = [];
    const expect = (good, what) => good || wrong.push(what);
    const get = (id) => document.getElementById(id);
    const number = () => get("number").textContent;
    const choose = (name) => [...get("placeButtons").children].find((each) => each.textContent === name).click();
    const tick = () => document.querySelectorAll('[aria-checked="false"]').forEach((each) => each.click());
    const titles = () => [...get("steps").children].map((each) => each.textContent.replace(/^\S+\s+/, ""));

    expect(get("places").open, "The page asks for the place");
    expect(get("placeButtons").children.length === 6, "Two places, three stations and all steps");
    choose("Station 1, Right");
    expect(!get("places").open && get("place").textContent === "Station 1, Right", "The place is shown");
    expect(number() === "Step 1 of 2", "Only the steps for this place count");
    expect(titles().join() === [instruction.steps[0].title, instruction.steps[2].title].join(), "Only these steps are in the list");

    if (document.querySelector('[aria-checked="false"]')) {
        get("steps").children[1].click();
        expect(number() === "Step 1 of 2" && document.querySelector(".reminder") !== null, "Open checks hold the operator back in the list too");
        tick();
    }
    get("steps").children[1].click();
    expect(number() === "Step 2 of 2" && get("next").disabled, "The list goes to a step");
    expect(get("steps").children[1].getAttribute("aria-current") === "step", "The current step is highlighted");
    expect(get("steps").children[0].className === "done", "The first step is done");
    const waiting = document.querySelector(".wait");
    expect(waiting?.textContent.includes(instruction.steps[1].title + " (Station 1, Left)"), "The step says what it waits for");
    waiting?.querySelector("button").click();
    expect(document.querySelector(".wait") === null, "The operator can say that it is finished");

    get("place").click();
    choose("Station 3");
    expect(get("panel").textContent.includes("no steps") && get("next").disabled, "A station without steps says so");
    choose("Station 2");
    expect(number() === "Step 1 of 1" && get("title").textContent === instruction.steps[3].title, "Another station has other steps");
    choose("All steps");
    expect(number() === "Step 4 of 4", "All steps can be shown");
    return wrong;
}

const folder = mkdtempSync(join(tmpdir(), "stations-"));
let wrong;
try {
    cpSync(dirname(resolve(process.argv[2])), folder, { recursive: true });
    appendFileSync(join(folder, "instruction.js"), kDivided);
    wrong = await evaluateIn(
        pathToFileURL(join(folder, "index.html")).href,
        `(async () => {
            while (document.readyState !== "complete") {
                await new Promise((r) => setTimeout(r, 50));
            }
            return (${useIt})();
        })()`,
        ["--window-size=1280,800"],
    );
} finally {
    rmSync(folder, { recursive: true, force: true });
}
wrong.forEach((each) => console.log("WRONG: " + each));
console.log(wrong.length === 0 ? "All good" : "");
process.exitCode = wrong.length === 0 ? 0 : 1;
