// Moves the triangles of flexible parts. Each point follows the two points of the line that it is between, as the
// maths in src/flexible does. The shapes of the line come ready from Author.

const kNumbers = 7; // For each point of the line: its place, and its frame as a quaternion
const kMatrix = 12; // Three rows with four numbers each

/// The nine numbers of a rotation, row by row
function rotation(x, y, z, w) {
    return [
        1 - 2 * (y * y + z * z), 2 * (x * y - z * w), 2 * (x * z + y * w),
        2 * (x * y + z * w), 1 - 2 * (x * x + z * z), 2 * (y * z - x * w),
        2 * (x * z - y * w), 2 * (y * z + x * w), 1 - 2 * (x * x + y * y),
    ]; // prettier-ignore
}

export class Bend {
    /// `bend` is described in docs/browser_viewer.md. `points` are the places of the points in millimeters and
    /// `normals` their normals, both in the shape of the model, with three numbers each.
    constructor(bend, bytes, points, normals) {
        this.bend = bend;
        this.points = points;
        this.normals = normals;
        this.rest = new Float32Array(bytes, bend.rest, bend.line * kNumbers);
        this.along = new Uint16Array(bytes, bend.along, points.length / 3);
        this.steps = bend.steps.map(
            (step) => step && { heights: step.heights, widths: step.widths, lines: new Float32Array(bytes, step.start, step.heights.length * bend.line * kNumbers) },
        );
        this.line = new Float32Array(bend.line * kNumbers);
        this.places = new Float64Array(bend.line * kMatrix); // Moves a point from the shape of the model
        this.turns = new Float64Array(bend.line * kMatrix); // The same for a normal
    }

    /// Whether the part changes its shape during the step
    changesIn(step) {
        return (this.steps[step]?.heights.length ?? 0) > 1;
    }

    /// The stiff parts that go with this one, such as connectors: the number of each, and how it has moved since the shape
    /// of the model. `turn` is a quaternion about the origin, and `shift` comes after it.
    carried() {
        return (this.bend.carries ?? []).map(([part, at]) => {
            const rest = this.rest.subarray(at * kNumbers, (at + 1) * kNumbers);
            const now = this.line.subarray(at * kNumbers, (at + 1) * kNumbers);
            const [ax, ay, az, aw] = now.subarray(3);
            const [x, y, z, bw] = rest.subarray(3);
            const [bx, by, bz] = [-x, -y, -z]; // Back to the axes of the model first
            const turn = [
                aw * bx + ax * bw + ay * bz - az * by,
                aw * by - ax * bz + ay * bw + az * bx,
                aw * bz + ax * by - ay * bx + az * bw,
                aw * bw - ax * bx - ay * by - az * bz
            ];
            const m = rotation(...turn);
            const shift = [0, 1, 2].map((k) => now[k] - m[3 * k] * rest[0] - m[3 * k + 1] * rest[1] - m[3 * k + 2] * rest[2]);
            return { part, turn, shift };
        });
    }

    get isPlug() {
        return Boolean(this.bend.neck);
    }

    /// How wide a plug is on its way through its hole, for each point of its line. The same as WidthsOnTheWay in
    /// src/flexible/src/plug.cpp. `ahead` is the way that it still has to go, in the direction of its line.
    widthsOnTheWay(ahead, length) {
        const [from, to, diameter] = this.bend.neck;
        const narrow = diameter / 2;
        const soft = Math.min(narrow, Math.abs(ahead));
        return this.bend.radii.map((radius, i) => {
            const place = (length * i) / (this.bend.line - 1) + ahead;
            const outside = Math.max(from * length - place, place - to * length, 0); // Of the hole
            const share = outside === 0 ? 0 : outside < soft ? outside / soft : 1;
            const start = narrow / radius;
            return radius > narrow ? start + (1 - start) * share * share * (3 - 2 * share) : 1;
        });
    }

    /// Writes the points of a plug that still has to move by this vector to arrive. The caller moves the mesh itself.
    showOnTheWay(ahead, outPoints) {
        const end = (this.bend.line - 1) * kNumbers;
        const along = [0, 1, 2].map((k) => this.rest[end + k] - this.rest[k]);
        const length = Math.hypot(...along);
        const way = along.reduce((sum, each, k) => sum + each * ahead[k], 0) / length;
        this.line.set(this.rest);
        this.widthsOnTheWay(way, length).forEach((width, i) => this.setMatrices(i, 1, width));
        this.eachPoint((i, piece, share) => this.follow(this.places, piece, share, this.points, 1, i, outPoints));
    }

    /// Writes the points and normals for this moment of the step, from 0 to 1.
    show(step, progress, outPoints, outNormals) {
        const shapes = this.steps[step];
        if (!shapes) {
            outPoints.set(this.points);
            outNormals.set(this.normals);
            this.line.set(this.rest);
            return;
        }
        this.setLine(shapes, Math.min(1, Math.max(0, progress)));
        this.eachPoint((i, piece, share) => {
            this.follow(this.places, piece, share, this.points, 1, i, outPoints);
            this.follow(this.turns, piece, share, this.normals, 0, i, outNormals);
        });
    }

    /// Calls `use` for each point of the mesh, with the piece of the line that it is at, and how far along that.
    eachPoint(use) {
        const last = this.bend.line - 1;
        for (let i = 0; i < this.along.length; ++i) {
            const place = (this.along[i] / 65535) * last;
            const piece = Math.min(last - 1, Math.floor(place));
            use(i, piece, place - piece);
        }
    }

    /// One point, moved along with both ends of its piece, and mixed
    follow(matrices, piece, share, from, shift, i, to) {
        const a = piece * kMatrix;
        const x = from[3 * i];
        const y = from[3 * i + 1];
        const z = from[3 * i + 2];
        for (let row = 0; row < 3; ++row) {
            const m = a + 4 * row;
            const n = m + kMatrix;
            const start = matrices[m] * x + matrices[m + 1] * y + matrices[m + 2] * z + matrices[m + 3] * shift;
            const end = matrices[n] * x + matrices[n + 1] * y + matrices[n + 2] * z + matrices[n + 3] * shift;
            to[3 * i + row] = start + (end - start) * share;
        }
    }

    /// The line at this moment, between two of the shapes that Author has worked out
    setLine({ heights, widths, lines }, progress) {
        const at = progress * (heights.length - 1);
        const before = Math.min(Math.max(0, heights.length - 2), Math.floor(at));
        const after = Math.min(heights.length - 1, before + 1);
        const share = after === before ? 0 : at - before;
        const size = this.bend.line * kNumbers;
        const a = lines.subarray(before * size, (before + 1) * size);
        const b = lines.subarray(after * size, (after + 1) * size);
        for (let i = 0; i < size; i += kNumbers) {
            // The same frame has two quaternions. The closer one goes the short way round.
            const same = a[i + 3] * b[i + 3] + a[i + 4] * b[i + 4] + a[i + 5] * b[i + 5] + a[i + 6] * b[i + 6] < 0 ? -1 : 1;
            for (let k = 0; k < kNumbers; ++k) {
                this.line[i + k] = a[i + k] * (1 - share) + b[i + k] * share * (k < 3 ? 1 : same);
            }
            const length = Math.hypot(...this.line.subarray(i + 3, i + kNumbers));
            for (let k = 3; k < kNumbers; ++k) {
                this.line[i + k] /= length;
            }
        }
        const height = heights[before] * (1 - share) + heights[after] * share;
        const width = widths ? widths[before] * (1 - share) + widths[after] * share : 1;
        for (let i = 0; i < this.bend.line; ++i) {
            this.setMatrices(i, height, width);
        }
    }

    /// From the shape of the model to the frame of the line there, squeezed in that frame, and back out at the new place
    setMatrices(i, height, width = 1) {
        const rest = this.rest.subarray(i * kNumbers, (i + 1) * kNumbers);
        const now = this.line.subarray(i * kNumbers, (i + 1) * kNumbers);
        const from = rotation(...rest.subarray(3));
        const to = rotation(...now.subarray(3));
        const squeeze = [1, width / Math.sqrt(height), width * height]; // Rubber gets wider as it gets lower.
        const lift = this.bend.floor * (1 - height) * width; // The lowest side stays in its place.
        for (let row = 0; row < 3; ++row) {
            const m = i * kMatrix + 4 * row;
            this.places[m + 3] = now[row] + to[3 * row + 2] * lift;
            for (let column = 0; column < 3; ++column) {
                let place = 0;
                let turn = 0;
                for (let k = 0; k < 3; ++k) {
                    const both = to[3 * row + k] * from[3 * column + k];
                    place += both * squeeze[k];
                    turn += both;
                }
                this.places[m + column] = place;
                this.turns[m + column] = turn;
                this.places[m + 3] -= place * rest[column];
            }
        }
    }
}
