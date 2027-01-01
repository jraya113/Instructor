// Tests how the browser viewer judges answers, with the examples that src/checklists is tested with too.
// Run with: node --test tests/browser/answers.test.mjs
import assert from "node:assert/strict";
import { readFileSync } from "node:fs";
import { test } from "node:test";

const read = (path) => readFileSync(new URL(path, import.meta.url), "utf8");
// The viewer has no package.json that would make its files modules, so Node.js gets the text.
const { isFinished, judge, limitsOf } = await import("data:text/javascript," + encodeURIComponent(read("../../apps/browser/viewer/answers.js")));

test("Answers are judged as in Operator", () => {
    const examples = JSON.parse(read("../files/answers.json"));
    assert.ok(examples.length > 0);
    for (const { question, value, note, verdict, why, isFinished: wanted, limits } of examples) {
        const about = JSON.stringify({ question, value, note });
        assert.deepEqual(judge(question, value), { verdict, why }, about);
        assert.equal(isFinished(question, { value, note }), wanted, about);
        if (limits !== undefined) {
            assert.equal(limitsOf(question), limits, about);
        }
    }
});
