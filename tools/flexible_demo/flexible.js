// The maths of flexible parts: finds the line that a part bends along, and bends its mesh to other shapes of that line.
// It needs no library, so that it can be tested alone. Points are [x, y, z] in millimeters, rotations are quaternions
// [x, y, z, w]. This is the trial of docs/flexible_parts.md, which src/flexible will do in C++.

export const add = (a, b) => [a[0] + b[0], a[1] + b[1], a[2] + b[2]];
export const sub = (a, b) => [a[0] - b[0], a[1] - b[1], a[2] - b[2]];
export const scale = (a, s) => [a[0] * s, a[1] * s, a[2] * s];
export const dot = (a, b) => a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
export const cross = (a, b) => [a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]];
export const length = (a) => Math.hypot(...a);
export const unit = (a) => scale(a, 1 / (length(a) || 1));
export const mix = (a, b, t) => add(scale(a, 1 - t), scale(b, t));

const times = (a, b) => [
    a[3] * b[0] + a[0] * b[3] + a[1] * b[2] - a[2] * b[1],
    a[3] * b[1] - a[0] * b[2] + a[1] * b[3] + a[2] * b[0],
    a[3] * b[2] + a[0] * b[1] - a[1] * b[0] + a[2] * b[3],
    a[3] * b[3] - a[0] * b[0] - a[1] * b[1] - a[2] * b[2]
];
const back = (q) => [-q[0], -q[1], -q[2], q[3]];
export const turn = (q, v) => {
    const u = [q[0], q[1], q[2]];
    const t = scale(cross(u, v), 2);
    return add(add(v, scale(t, q[3])), cross(u, t));
};
/// A rotation as axis times angle, the shorter way round, and back
const toVector = (q) => {
    const sign = q[3] < 0 ? -1 : 1;
    const s = Math.hypot(q[0], q[1], q[2]);
    return s < 1e-12 ? [0, 0, 0] : scale([q[0], q[1], q[2]], (sign * 2 * Math.atan2(s, sign * q[3])) / s);
};
const fromVector = (v) => {
    const angle = length(v);
    return angle < 1e-12 ? [0, 0, 0, 1] : [...scale(v, Math.sin(angle / 2) / angle), Math.cos(angle / 2)];
};
/// The rotation that turns x, y and z to these directions, which are at right angles to each other
const fromAxes = (x, y, z) => {
    const trace = x[0] + y[1] + z[2];
    let q;
    if (trace > 0) q = [y[2] - z[1], z[0] - x[2], x[1] - y[0], 1 + trace];
    else if (x[0] > y[1] && x[0] > z[2]) q = [1 + x[0] - y[1] - z[2], y[0] + x[1], z[0] + x[2], y[2] - z[1]];
    else if (y[1] > z[2]) q = [y[0] + x[1], 1 + y[1] - x[0] - z[2], z[1] + y[2], z[0] - x[2]];
    else q = [z[0] + x[2], z[1] + y[2], 1 + z[2] - x[0] - y[1], x[1] - y[0]];
    return scale4(q, 1 / Math.hypot(...q));
};
/// The shortest turn from one direction to another
const turnBetween = (a, b) => {
    const q = [...cross(a, b), 1 + dot(a, b)];
    return q[3] < 1e-9 ? [0, 0, 0, 1] : scale4(q, 1 / Math.hypot(...q));
};
const scale4 = (q, s) => q.map((v) => v * s);

/// A smooth line (centripetal Catmull-Rom) through these points
export function smooth(points, perSpan = 24) {
    if (points.length < 3) return points;
    const p = [sub(scale(points[0], 2), points[1]), ...points, sub(scale(points.at(-1), 2), points.at(-2))];
    const out = [];
    for (let i = 1; i < p.length - 2; ++i) {
        const t = [0];
        for (let k = 0; k < 3; ++k) t.push(t[k] + Math.sqrt(length(sub(p[i + k], p[i + k - 1]))) + 1e-9);
        for (let k = 0; k < perSpan; ++k) {
            const u = t[1] + ((t[2] - t[1]) * k) / perSpan;
            const at = (a, b, ta, tb) => mix(a, b, (u - ta) / (tb - ta));
            const a = at(p[i - 1], p[i], t[0], t[1]);
            const b = at(p[i], p[i + 1], t[1], t[2]);
            const c = at(p[i + 1], p[i + 2], t[2], t[3]);
            out.push(at(at(a, b, t[0], t[2]), at(b, c, t[1], t[3]), t[1], t[2]));
        }
    }
    return [...out, points.at(-1)];
}

export const lengthOf = (line) => line.slice(1).reduce((sum, p, i) => sum + length(sub(p, line[i])), 0);

/// `count` + 1 points along the line with the same distance. When the line is too short for `total`, it goes on
/// straight. When it is too long, the rest is left out. So a part never gets longer or shorter.
export function evenly(line, count, total = lengthOf(line)) {
    const step = total / count;
    const out = [line[0]];
    let i = 1;
    let from = line[0];
    let left = step;
    while (out.length <= count) {
        const isPast = i >= line.length;
        const way = isPast ? unit(sub(line.at(-1), line.at(-2))) : sub(line[i], from);
        const size = isPast ? Infinity : length(way);
        if (size < left) {
            left -= size;
            from = line[i++];
        } else {
            from = add(from, scale(unit(way), left));
            out.push(from);
            left = step;
        }
    }
    return out;
}

/// The line with a frame at each point: x runs along it. For a sheet, y is always `across`. Otherwise the frames
/// turn as little as possible, so that a cable is not twisted.
export function framed(points, { across, up = [0, 0, 1], closed = false } = {}) {
    const last = points.length - 1;
    const along = points.map((p, i) => {
        const before = i > 0 ? sub(p, points[i - 1]) : closed ? sub(points[last], points[last - 1]) : null;
        const after = i < last ? sub(points[i + 1], p) : closed ? sub(points[1], points[0]) : null;
        return unit(add(unit(before ?? after), unit(after ?? before)));
    });
    let y = unit(across ?? cross(Math.abs(dot(unit(up), along[0])) > 0.95 ? [1, 0.3, 0] : up, along[0]));
    const frames = along.map((x) => {
        y = unit(sub(across ?? y, scale(x, dot(across ?? y, x))));
        return fromAxes(x, y, cross(x, y));
    });
    return { points, frames };
}

/// A shape as bends from each point to the next. Between two shapes these can be mixed, and the length stays.
function bendsOf({ points, frames }) {
    return {
        steps: points.slice(1).map((p, i) => turn(back(frames[i]), sub(p, points[i]))),
        bends: frames.slice(1).map((q, i) => toVector(times(back(frames[i]), q)))
    };
}

/// The shape between `a` and `b`, at `t` from 0 to 1. `held` is the point (from 0 to 1 along the line) that goes the
/// straight way. With `bothEnds` the ends go the straight way, for a part that is held at both.
export function between(a, b, t, { held = 0, bothEnds = false } = {}) {
    const from = bendsOf(a);
    const to = bendsOf(b);
    const count = a.points.length;
    const start = Math.round(held * (count - 1));
    const points = new Array(count);
    const frames = new Array(count);
    points[start] = mix(a.points[start], b.points[start], t);
    frames[start] = times(a.frames[start], fromVector(scale(toVector(times(back(a.frames[start]), b.frames[start])), t)));
    const stepAt = (i) => scale(unit(mix(from.steps[i], to.steps[i], t)), length(from.steps[i]) * (1 - t) + length(to.steps[i]) * t);
    const bendAt = (i) => fromVector(mix(from.bends[i], to.bends[i], t));
    for (let i = start; i < count - 1; ++i) {
        points[i + 1] = add(points[i], turn(frames[i], stepAt(i)));
        frames[i + 1] = times(frames[i], bendAt(i));
    }
    for (let i = start; i > 0; --i) {
        frames[i - 1] = times(frames[i], back(bendAt(i - 1)));
        points[i - 1] = sub(points[i], turn(frames[i - 1], stepAt(i - 1)));
    }
    if (bothEnds) {
        const first = sub(mix(a.points[0], b.points[0], t), points[0]);
        const end = sub(mix(a.points.at(-1), b.points.at(-1), t), points.at(-1));
        for (let i = 0; i < count; ++i) points[i] = add(points[i], mix(first, end, i / (count - 1)));
    }
    return { points, frames };
}

/// Splits triangles until none is longer than `longest`, because a flat triangle cannot bend. Corners are
/// { p, n }: place and normal. Neighbors split the same edge at the same place, so no gaps open.
export function refined(triangles, longest, across) {
    const size = (a, b) => {
        const d = sub(a.p, b.p);
        return length(across ? sub(d, scale(across, dot(d, across))) : d);
    };
    const out = [];
    const open = [...triangles];
    while (open.length > 0) {
        const [a, b, c] = open.pop();
        const sizes = [size(a, b), size(b, c), size(c, a)];
        const most = Math.max(...sizes);
        if (most <= longest) {
            out.push([a, b, c]);
            continue;
        }
        const [p, q, r] = sizes[0] === most ? [a, b, c] : sizes[1] === most ? [b, c, a] : [c, a, b];
        const m = { p: scale(add(p.p, q.p), 0.5), n: unit(add(p.n, q.n)) };
        open.push([p, m, r], [m, q, r]);
    }
    return out;
}

/// Where a point is along the line: the index of the piece, and how far on it from 0 to 1
function placeOn(points, p, across) {
    let best = { distance: Infinity };
    for (let i = 0; i + 1 < points.length; ++i) {
        const way = sub(points[i + 1], points[i]);
        const t = Math.min(1, Math.max(0, dot(sub(p, points[i]), way) / dot(way, way)));
        let d = sub(p, add(points[i], scale(way, t)));
        if (across) d = sub(d, scale(across, dot(d, across)));
        if (dot(d, d) < best.distance) best = { distance: dot(d, d), i, t };
    }
    return best;
}

/// Finds the line in the middle of a cable, hose or rolled sheet from its triangles alone. It walks over the surface
/// from one end to the other to see the rough way, and then cuts the part at right angles to it a few times.
export function middleLine(triangles, count, across) {
    const ids = new Map();
    const places = [];
    const next = [];
    const idOf = ({ p }) => {
        const key = p.map((v) => Math.round(v * 1000)).join();
        if (!ids.has(key)) {
            ids.set(key, places.length);
            places.push(p);
            next.push(new Map());
        }
        return ids.get(key);
    };
    const flat = (d) => (across ? sub(d, scale(across, dot(d, across))) : d);
    for (const triangle of triangles) {
        const [a, b, c] = triangle.map(idOf);
        for (const [i, j] of [[a, b], [b, c], [c, a]]) {
            const way = length(flat(sub(places[i], places[j])));
            next[i].set(j, way);
            next[j].set(i, way);
        }
    }
    const waysFrom = (start) => {
        const ways = places.map(() => Infinity);
        ways[start] = 0;
        const heap = [[0, start]];
        while (heap.length > 0) {
            const [way, i] = heap[0];
            const last = heap.pop();
            if (heap.length > 0) {
                let at = 0;
                for (;;) {
                    let child = 2 * at + 1;
                    if (child + 1 < heap.length && heap[child + 1][0] < heap[child][0]) ++child;
                    if (child >= heap.length || heap[child][0] >= last[0]) break;
                    heap[at] = heap[child];
                    at = child;
                }
                heap[at] = last;
            }
            if (way > ways[i]) continue;
            for (const [j, more] of next[i]) {
                if (way + more < ways[j] - 1e-9) {
                    ways[j] = way + more;
                    let at = heap.push([ways[j], j]) - 1;
                    while (at > 0 && heap[(at - 1) >> 1][0] > heap[at][0]) {
                        [heap[at], heap[(at - 1) >> 1]] = [heap[(at - 1) >> 1], heap[at]];
                        at = (at - 1) >> 1;
                    }
                }
            }
        }
        return ways;
    };
    const farthest = (ways) => ways.reduce((best, way, i) => (way < Infinity && way > ways[best] ? i : best), 0);
    const ways = waysFrom(farthest(waysFrom(0)));
    const total = ways[farthest(ways)];

    // First roughly: the middle of the surface in each band of the same distance. A band is about as long as the part
    // is thick, because it lies across the part at a slant.
    const areaOf = ([a, b, c]) => length(cross(sub(b.p, a.p), sub(c.p, a.p))) / 2;
    const surface = triangles.reduce((sum, t) => sum + areaOf(t), 0);
    const thick = across ? (3 * total) / count : surface / total / 2;
    const bands = Array.from({ length: Math.max(3, Math.round(total / thick)) }, () => ({ weight: 0, sum: [0, 0, 0] }));
    for (const triangle of triangles) {
        const way = triangle.reduce((sum, corner) => sum + ways[idOf(corner)], 0) / 3;
        const band = bands[Math.min(bands.length - 1, Math.floor((way / total) * bands.length))];
        const weight = areaOf(triangle);
        band.weight += weight;
        for (const { p } of triangle) band.sum = add(band.sum, scale(p, weight / 3));
    }
    // The line of a sheet lies in one plane across it: in the middle, whatever the triangles look like.
    const sideways = across ? places.map((p) => dot(p, across)) : [];
    const half = across ? sideways.reduce((a, b) => Math.min(a, b)) / 2 + sideways.reduce((a, b) => Math.max(a, b)) / 2 : 0;
    const centered = (p) => (across ? add(flat(p), scale(across, half)) : p);
    let line = smooth(bands.filter(({ weight }) => weight > 0).map(({ weight, sum }) => centered(scale(sum, 1 / weight))));

    // Then exactly: cut the part at a right angle to the line, and take the middle of the cut.
    for (let round = 0; round < 5; ++round) {
        line = evenly(line, count);
        const reach = Math.ceil(thick / (total / count)) + 2; // Only the part near the cut, not another loop of a coil
        const near = Array.from({ length: count + 1 }, () => []);
        for (const triangle of triangles) {
            const { i } = placeOn(line, scale(add(add(triangle[0].p, triangle[1].p), triangle[2].p), 1 / 3), across);
            for (let k = Math.max(0, i - reach); k <= Math.min(count, i + reach); ++k) near[k].push(triangle);
        }
        const points = line;
        const middles = [];
        for (let k = 1; k < count; ++k) {
            const way = unit(sub(points[k + 1], points[k - 1]));
            let weight = 0;
            let sum = [0, 0, 0];
            for (const triangle of near[k]) {
                const heights = triangle.map(({ p }) => dot(sub(p, points[k]), way));
                const cuts = [];
                for (const [i, j] of [[0, 1], [1, 2], [2, 0]]) {
                    if (heights[i] < 0 !== heights[j] < 0) {
                        cuts.push(mix(triangle[i].p, triangle[j].p, heights[i] / (heights[i] - heights[j])));
                    }
                }
                if (cuts.length === 2) {
                    const size = length(sub(cuts[1], cuts[0]));
                    weight += size;
                    sum = add(sum, scale(add(cuts[0], cuts[1]), size / 2));
                }
            }
            if (weight > 0) middles.push(centered(scale(sum, 1 / weight)));
        }
        // The ends: go on with the same bend, until the last corner of the part. The surface says which end a corner
        // belongs to, because those of a sheet around a pipe nearly touch.
        const toEnd = (last, isEnd) => {
            const [c, b, a] = last;
            const bend = toVector(turnBetween(unit(sub(b, a)), unit(sub(c, b))));
            const step = length(sub(c, b));
            const corners = places.filter((p, i) => (isEnd ? total - ways[i] : ways[i]) < total / 3);
            let way = unit(sub(c, b));
            const out = [c];
            for (let k = 0; k < 4 * inner + 4; ++k) {
                way = turn(fromVector(bend), way);
                const from = out.at(-1);
                const close = corners.filter((p) => length(flat(sub(p, from))) < 2 * thick);
                const ahead = Math.max(0, ...close.map((p) => dot(sub(p, from), way)));
                if (ahead < step * 0.01) break;
                out.push(add(from, scale(way, Math.min(step, ahead))));
                if (ahead <= step) break;
            }
            return out.slice(1);
        };
        const inner = Math.min(3, Math.floor(middles.length / 4)); // Cuts close to an end can miss a part of it.
        const middle = middles.slice(inner, middles.length - inner);
        line = [...toEnd(middle.slice(0, 3), false).reverse(), ...middle, ...toEnd(middle.slice(-3).reverse(), true)];
    }
    return evenly(line, count);
}

/// Ties each corner to the line. `rest` is the line with frames, in the shape that the mesh has now.
export function bind(corners, rest, across) {
    return corners.map(({ p, n }) => {
        const { i, t } = placeOn(rest.points, p, across);
        const at = (k, v) => turn(back(rest.frames[k]), v);
        return { i, t, a: at(i, sub(p, rest.points[i])), b: at(i + 1, sub(p, rest.points[i + 1])), na: at(i, n), nb: at(i + 1, n) };
    });
}

/// The mesh in another shape. `squeeze` makes it thinner (below 1) or thicker, from `floor` up, and as much wider.
export function bent(ties, shape, positions, normals, { squeeze = 1, floor = 0 } = {}) {
    const press = squeeze === 1 ? (v) => v : ([x, y, z]) => [x, y / Math.sqrt(squeeze), floor + (z - floor) * squeeze];
    ties.forEach(({ i, t, a, b, na, nb }, k) => {
        const p = mix(add(shape.points[i], turn(shape.frames[i], press(a))), add(shape.points[i + 1], turn(shape.frames[i + 1], press(b))), t);
        const n = unit(mix(turn(shape.frames[i], na), turn(shape.frames[i + 1], nb), t));
        positions.set(p, 3 * k);
        normals.set(n, 3 * k);
    });
}

/// The tightest bend of a line, as a radius. Compared with what the cable allows.
export function tightestBend(points) {
    let radius = Infinity;
    for (let i = 1; i + 1 < points.length; ++i) {
        const a = sub(points[i], points[i - 1]);
        const b = sub(points[i + 1], points[i]);
        const angle = Math.atan2(length(cross(a, b)), dot(a, b));
        if (angle > 1e-6) radius = Math.min(radius, (length(a) + length(b)) / 2 / angle);
    }
    return radius;
}

/// Triangles of a profile that is pulled along a line, like a CAD program exports them: long ones where it is
/// straight. Only the demo and the test need this. `outline` has [y, z] points, against the clock seen from the end.
export function pulled({ points, frames }, outline, { closed = false } = {}) {
    const rings = points.map((p, i) => outline.map(([y, z]) => add(p, turn(frames[i], [0, y, z]))));
    const triangles = [];
    const face = (a, b, c) => {
        const n = unit(cross(sub(b, a), sub(c, a)));
        triangles.push([a, b, c].map((p) => ({ p, n })));
    };
    const count = outline.length;
    const isSharp = outline.map((p, i) => {
        const [a, b] = [outline.at(i - 1), outline[(i + 1) % count]];
        const [u, v] = [[p[0] - a[0], p[1] - a[1]], [b[0] - p[0], b[1] - p[1]]];
        return Math.atan2(Math.abs(u[0] * v[1] - u[1] * v[0]), u[0] * v[0] + u[1] * v[1]) > 0.6;
    });
    const sideNormal = (k) => {
        const [a, b] = [outline[k], outline[(k + 1) % count]];
        return unit([0, b[1] - a[1], a[0] - b[0]]);
    };
    for (let i = 0; i + 1 < rings.length; ++i) {
        for (let k = 0; k < count; ++k) {
            const j = (k + 1) % count;
            const here = sideNormal(k);
            const na = isSharp[k] ? here : unit(add(here, sideNormal((k + count - 1) % count)));
            const nb = isSharp[j] ? here : unit(add(here, sideNormal(j)));
            const corner = (r, c, n) => ({ p: rings[r][c], n: turn(frames[r], n) });
            const [a, b, c, d] = [corner(i, k, na), corner(i + 1, k, na), corner(i + 1, j, nb), corner(i, j, nb)];
            triangles.push([a, c, b], [a, d, c]);
        }
    }
    if (!closed) {
        for (const [ring, isStart] of [[rings[0], true], [rings.at(-1), false]]) {
            const middle = scale(ring.reduce(add), 1 / count);
            for (let k = 0; k < count; ++k) {
                const [a, b] = [ring[k], ring[(k + 1) % count]];
                isStart ? face(middle, b, a) : face(middle, a, b);
            }
        }
    }
    return triangles;
}

export const circle = (radius, count = 16) =>
    Array.from({ length: count }, (_, k) => [radius * Math.cos((2 * Math.PI * k) / count), radius * Math.sin((2 * Math.PI * k) / count)]);
