// Tests how the browser viewer moves through the steps, with the examples that src/core is tested with too.
// Run with: node --test tests/browser/progress.test.mjs
import assert from "node:assert/strict";
import { readFileSync } from "node:fs";
import { test } from "node:test";

const read = (path) => readFileSync(new URL(path, import.meta.url), "utf8");
// The viewer has no package.json that would make its files modules, so Node.js gets the text.
const { Progress } = await import("data:text/javascript," + encodeURIComponent(read("../../apps/browser/viewer/progress.js")));

const sorted = (all) => [...all].sort((a, b) => a - b);

function stateOf(progress) {
    const { position, number, own, openChecks, waitsFor, isHeld } = progress;
    const doneChecks = sorted((progress.step?.notes ?? []).keys()).filter((i) => progress.hasDone(i));
    return { position, number, own, doneSteps: sorted(progress.doneSteps), doneChecks, openChecks, waitsFor, isHeld };
}

test("The rules are the same as in Operator", () => {
    const { steps, examples } = JSON.parse(read("../files/progress.json"));
    assert.ok(examples.length > 0);
    for (const example of examples) {
        const progress = new Progress(steps);
        example.do.forEach(([name, ...values]) => progress[name](...values));
        const state = stateOf(progress);
        for (const [key, wanted] of Object.entries(example.expect)) {
            assert.deepEqual(state[key], wanted, example.name + ": " + key);
        }
    }
});

test("There can be no step for a place", () => {
    const progress = new Progress([{ id: "a", station: "s1", notes: [{ kind: "check" }] }]);
    progress.choosePlace("s2");
    assert.equal(progress.step, undefined);
    assert.equal(progress.number, 0);
    assert.equal(progress.isHeld, false);
    progress.choosePlace("s1");
    assert.equal(progress.number, 1);
    assert.ok(progress.isLast);
});
