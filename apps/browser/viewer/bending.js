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
            (step) => step && { heights: step.heights, lines: new Float32Array(bytes, step.start, step.heights.length * bend.line * kNumbers) },
        );
        this.line = new Float32Array(bend.line * kNumbers);
        this.places = new Float64Array(bend.line * kMatrix); // Moves a point from the shape of the model
        this.turns = new Float64Array(bend.line * kMatrix); // The same for a normal
    }

    /// Whether the part changes its shape during the step
    changesIn(step) {
        return (this.steps[step]?.heights.length ?? 0) > 1;
    }

    /// Writes the points and normals for this moment of the step, from 0 to 1.
    show(step, progress, outPoints, outNormals) {
        const shapes = this.steps[step];
        if (!shapes) {
            outPoints.set(this.points);
            outNormals.set(this.normals);
            return;
        }
        this.setLine(shapes, Math.min(1, Math.max(0, progress)));
        const last = this.bend.line - 1;
        for (let i = 0; i < this.along.length; ++i) {
            const place = (this.along[i] / 65535) * last;
            const piece = Math.min(last - 1, Math.floor(place));
            this.follow(this.places, piece, place - piece, this.points, 1, i, outPoints);
            this.follow(this.turns, piece, place - piece, this.normals, 0, i, outNormals);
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
    setLine({ heights, lines }, progress) {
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
        for (let i = 0; i < this.bend.line; ++i) {
            this.setMatrices(i, height);
        }
    }

    /// From the shape of the model to the frame of the line there, squeezed in that frame, and back out at the new place
    setMatrices(i, height) {
        const rest = this.rest.subarray(i * kNumbers, (i + 1) * kNumbers);
        const now = this.line.subarray(i * kNumbers, (i + 1) * kNumbers);
        const from = rotation(...rest.subarray(3));
        const to = rotation(...now.subarray(3));
        const squeeze = [1, 1 / Math.sqrt(height), height]; // Rubber gets wider as it gets lower.
        const lift = this.bend.floor * (1 - height); // The lowest side stays in its place.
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
