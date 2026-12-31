// Tests how the browser viewer bends flexible parts. Run with: node --test tests/browser/bending.test.mjs
import assert from "node:assert/strict";
import { readFileSync } from "node:fs";
import { test } from "node:test";

// The viewer has no package.json that would make its files modules, so Node.js gets the text.
const source = readFileSync(new URL("../../apps/browser/viewer/bending.js", import.meta.url), "utf8");
const { Bend } = await import("data:text/javascript," + encodeURIComponent(source));

const kUpright = [0, 0, 0, 1];
const kToY = [0, 0, Math.SQRT1_2, Math.SQRT1_2]; // A quarter turn about z: x becomes y

/// A line of three points along x, which turns to run along y, and is squeezed from 1.5 to 1 in the step after that
function makeBend(points, normals) {
    const rest = [0, 10, 20].flatMap((x) => [x, 0, 0, ...kUpright]);
    const turned = [0, 10, 20].flatMap((y) => [0, y, 0, ...kToY]);
    const lines = new Float32Array([...rest, ...rest, ...turned, ...rest, ...rest]);
    const along = new Uint16Array(points.length / 3).map((_, i) => (points[3 * i] / 20) * 65535);
    const bytes = new ArrayBuffer(lines.byteLength + along.byteLength);
    new Float32Array(bytes, 0, lines.length).set(lines);
    new Uint16Array(bytes, lines.byteLength).set(along);
    const size = 3 * 7 * 4; // Bytes of one line
    const steps = [null, { start: size, heights: [1, 1] }, { start: 3 * size, heights: [1.5, 1] }];
    return new Bend({ line: 3, floor: -2, rest: 0, along: lines.byteLength, steps }, bytes, new Float32Array(points), new Float32Array(normals));
}

function shown(bend, step, progress, count) {
    const points = new Float32Array(count * 3);
    const normals = new Float32Array(count * 3);
    bend.show(step, progress, points, normals);
    return { points: [...points], normals: [...normals] };
}

function near(actual, expected) {
    actual.forEach((value, i) => assert.ok(Math.abs(value - expected[i]) < 1e-3, `${actual} is not ${expected}`));
}

const kPoints = [5, 3, 0, 20, 0, 2, 10, 0, -2];
const kNormals = [0, 1, 0, 0, 0, 1, 0, 0, -1];

test("A part has the shape of the model until a step changes it", () => {
    const bend = makeBend(kPoints, kNormals);
    near(shown(bend, 0, 0.5, 3).points, kPoints);
    near(shown(bend, 1, 0, 3).points, kPoints);
    assert.equal(bend.changesIn(0), false);
    assert.equal(bend.changesIn(1), true);
});

test("The points and normals follow the line", () => {
    const end = shown(makeBend(kPoints, kNormals), 1, 1, 3);
    near(end.points, [-3, 5, 0, 0, 20, 2, 0, 10, -2]);
    near(end.normals, [-1, 0, 0, 0, 0, 1, 0, 0, -1]);
});

test("A squeezed part keeps its lowest side in place and gets wider", () => {
    const start = shown(makeBend(kPoints, kNormals), 2, 0, 3).points;
    near(start, [5, 3 / Math.sqrt(1.5), 1, 20, 0, 4, 10, 0, -2]);
    near(shown(makeBend(kPoints, kNormals), 2, 1, 3).points, kPoints);
});

test("A plug is as narrow as its neck in the hole, and has its own shape in the end", () => {
    // Along x from 0 to 20, with the hole at the middle point. The wide end, at 20, stays outside.
    const rest = new Float32Array([0, 10, 20].flatMap((x) => [x, 0, 0, ...kUpright]));
    const points = new Float32Array([0, 0, 8, 10, 6, 0, 20, 0, 10]);
    const bytes = new ArrayBuffer(rest.byteLength + 8);
    new Float32Array(bytes, 0, rest.length).set(rest);
    new Uint16Array(bytes, rest.byteLength, 3).set([0, 32767.5, 65535]);
    const bend = new Bend({ line: 3, floor: -10, rest: 0, along: rest.byteLength, steps: [null], neck: [0.5, 0.5, 12], radii: [8, 6, 10] }, bytes, points, points);
    assert.equal(bend.isPlug, true);
    const out = new Float32Array(9);
    bend.showOnTheWay([10, 0, 0], out); // Its narrow end is in the hole now.
    near([...out], [0, 0, 6, 10, 6, 0, 20, 0, 10]);
    bend.showOnTheWay([0, 0, 0], out);
    near([...out], [...points]);
    assert.equal(makeBend(kPoints, kNormals).isPlug, false);
});

test("Connectors go with the end of their cable, and stretched parts get thinner", () => {
    const bend = makeBend(kPoints, kNormals);
    bend.bend.carries = [[4, 2]];
    shown(bend, 0, 1, 3);
    near(bend.carried()[0].shift, [0, 0, 0]);
    shown(bend, 1, 1, 3);
    const [{ part, turn, shift }] = bend.carried();
    assert.equal(part, 4);
    near(turn, kToY);
    near(shift, [0, 0, 0]); // The end was at x = 20, and is at y = 20 now. Only the turn is left.
    bend.steps[1].widths = [1, 0.5];
    near(shown(bend, 1, 1, 3).points, [-1.5, 5, 0, 0, 20, 1, 0, 10, -1]);
});
