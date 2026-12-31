import assert from "node:assert/strict";
import { test } from "node:test";
import * as f from "./flexible.js";

const distance = (p, line) => Math.min(...line.slice(1).map((b, i) => {
    const w = f.sub(b, line[i]); const t = Math.min(1, Math.max(0, f.dot(f.sub(p, line[i]), w) / f.dot(w, w)));
    return f.length(f.sub(p, f.add(line[i], f.scale(w, t))));
}));
// Straight pieces with only two points each, and arcs: what a CAD program gives
function cablePath() {
    const arc = (c, r, from, to) => Array.from({ length: 13 }, (_, i) => { const a = from + ((to - from) * i) / 12; return [c[0] + r * Math.cos(a), c[1] + r * Math.sin(a), 0]; });
    return [[0, 0, 0], ...arc([100, 30], 30, -Math.PI / 2, 0), ...arc([160, 80], 30, Math.PI, Math.PI / 2), [260, 110, 0]];
}
function volume(ps) { let v = 0; for (let i = 0; i < ps.length; i += 9) { const [a, b, c] = [0, 3, 6].map((k) => [...ps.slice(i + k, i + k + 3)]); v += f.dot(a, f.cross(b, c)) / 6; } return v; }

for (const [name, outline] of [["cable", f.circle(4)], ["flat cable", [[-8, -1.5], [8, -1.5], [8, 1.5], [-8, 1.5]]]]) {
    test(`${name}: the middle line is found from the triangles alone, and bending keeps length and volume`, () => {
        const path = cablePath();
        const triangles = f.refined(f.pulled(f.framed(path), outline), 4);
        const line = f.middleLine(triangles, 80);
        const off = Math.max(...line.map((p) => distance(p, path)));
        const real = f.lengthOf(path);
        console.log(name, "off", off.toFixed(3), "length", f.lengthOf(line).toFixed(2), "of", real.toFixed(2));
        assert.ok(off < 0.5); assert.ok(Math.abs(f.lengthOf(line) / real - 1) < 0.01);
        const rest = f.framed(line); const corners = triangles.flat(); const ties = f.bind(corners, rest);
        const ps = new Float64Array(corners.length * 3), ns = new Float64Array(corners.length * 3);
        f.bent(ties, rest, ps, ns);
        assert.ok(Math.max(...corners.map((c, k) => f.length(f.sub(c.p, [...ps.slice(3 * k, 3 * k + 3)])))) < 1e-9, "at rest nothing moves");
        const before = volume(ps); const total = f.lengthOf(line);
        const coil = f.framed(f.evenly(Array.from({ length: 200 }, (_, i) => [40 * Math.cos(i / 20), 40 * Math.sin(i / 20), i / 8]), 80, total));
        for (const t of [0.25, 0.5, 0.75, 1]) {
            const s = f.between(rest, coil, t); f.bent(ties, s, ps, ns);
            console.log(" t", t, "length", (f.lengthOf(s.points) / total).toFixed(5), "volume", (volume(ps) / before).toFixed(4));
            assert.ok(Math.abs(f.lengthOf(s.points) / total - 1) < 1e-3); assert.ok(Math.abs(volume(ps) / before - 1) < 0.02);
        }
        const s = f.between(rest, coil, 1);
        assert.ok(Math.max(...s.points.map((p, i) => f.length(f.sub(p, coil.points[i])))) < 1e-6, "reaches the shape");
    });
}
test("a sheet that is wrapped around a pipe opens to a flat one", () => {
    const across = [0, 1, 0];
    const gap = 0.04, r = 24;
    const path = Array.from({ length: 49 }, (_, i) => { const a = -Math.PI / 2 + gap + ((2 * Math.PI - 2 * gap) * i) / 48; return [r * Math.cos(a), 0, r * Math.sin(a)]; });
    const triangles = f.refined(f.pulled(f.framed(path, { across }), [[-90, -4], [90, -4], [90, 4], [-90, 4]]), 4, across);
    const line = f.middleLine(triangles, 60, across);
    const off = Math.max(...line.map((p) => Math.abs(Math.hypot(p[0], p[2]) - r)));
    console.log("sheet off", off.toFixed(3), "length", f.lengthOf(line).toFixed(2), "of", f.lengthOf(path).toFixed(2), "triangles", triangles.length);
    assert.ok(off < 0.5); assert.ok(Math.abs(f.lengthOf(line) / f.lengthOf(path) - 1) < 0.01);
    const rest = f.framed(line, { across }); const corners = triangles.flat(); const ties = f.bind(corners, rest, across);
    const total = f.lengthOf(line); const flat = f.framed(f.evenly([[-total / 2, 0, 60], [total / 2, 0, 60]], 60, total), { across });
    const ps = new Float64Array(corners.length * 3), ns = new Float64Array(corners.length * 3);
    f.bent(ties, flat, ps, ns);
    const z = []; for (let i = 2; i < ps.length; i += 3) z.push(ps[i]);
    console.log("thickness flat", Math.min(...z).toFixed(3), Math.max(...z).toFixed(3));
    assert.ok(z.every((v) => Math.abs(v - 60) < 4.6));
});
