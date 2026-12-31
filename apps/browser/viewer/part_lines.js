// The dark lines that make shaded parts clear: along their edges, and around round faces, which have no edge where they
// turn away. The same as src/viewer/src/part_lines.cpp does for Author and Operator. WebGL draws lines only one pixel
// wide, which is hardly seen on a tablet, so each line is a narrow rectangle here.
import { BackSide, BufferAttribute, Color, InstancedBufferAttribute, InstancedBufferGeometry, Mesh, ShaderMaterial, SRGBColorSpace, Vector2 } from "three";

const kWidth = 1.5; // In pixels of the page. These numbers are those of the C++ files.
const kSeeThroughEdges = 0.5;

/// The lines are a little closer to the user than the surfaces. The camera is at 0, 0, 0 here, so nothing moves aside.
const kEdgeVertices = `
    attribute vec3 from;
    attribute vec3 to;
    uniform vec2 lineSize;
    uniform float opacity;
    const float kCloser = 0.9995;

    // The part of a line behind the camera would come out on the wrong side.
    vec4 beforeCamera(vec4 end, vec4 other) {
        float ahead = end.z + end.w;
        return ahead < 0.0 && other.z + other.w > 0.0 ? mix(end, other, ahead / (ahead - other.z - other.w)) : end;
    }

    void main() {
        vec4 a = projectionMatrix * vec4((modelViewMatrix * vec4(from, 1.0)).xyz * kCloser, 1.0);
        vec4 b = projectionMatrix * vec4((modelViewMatrix * vec4(to, 1.0)).xyz * kCloser, 1.0);
        vec4 start = beforeCamera(a, b);
        vec4 end = beforeCamera(b, a);
        vec2 way = (end.xy / end.w - start.xy / start.w) / lineSize;
        vec2 along = dot(way, way) > 0.0 ? normalize(way) : vec2(1.0, 0.0);
        gl_Position = position.x < 0.0 ? start : end;
        // Half of the width to each side, and also beyond the ends, so that lines meet at the corners. But where see-through
        // lines overlap, dots would show.
        float beyond = opacity < 1.0 ? 0.0 : position.x;
        gl_Position.xy += 0.5 * (along * beyond + vec2(-along.y, along.x) * position.y) * lineSize * gl_Position.w;
    }`;

/// The outline is the back of the part, a little larger than the part itself. So only a rim of it is seen.
const kOutlineVertices = `
    uniform vec2 lineSize;

    void main() {
        gl_Position = projectionMatrix * modelViewMatrix * vec4(position, 1.0);
        vec4 outwards = projectionMatrix * modelViewMatrix * vec4(normal, 0.0);
        vec2 aside = (outwards.xy * gl_Position.w - gl_Position.xy * outwards.w) / lineSize;
        if (dot(aside, aside) > 0.0) {
            gl_Position.xy += normalize(aside) * lineSize * gl_Position.w;
        }
    }`;

const kColor = `
    uniform vec3 color;
    uniform float opacity;

    void main() {
        gl_FragColor = vec4(color, opacity);
        #include <colorspace_fragment>
    }`;

/// Darker than the part, and lighter for a dark part
function lineColorFor(part) {
    const { r, g, b } = part.getRGB({}, SRGBColorSpace);
    const isDark = 0.3 * r + 0.59 * g + 0.11 * b < 0.2;
    const mix = (value) => (isDark ? value + 0.5 * (1 - value) : 0.22 * value);
    return new Color().setRGB(mix(r), mix(g), mix(b), SRGBColorSpace);
}

/// Whether some face is round. Then its normals differ within a triangle.
function hasRoundFaces(geometry) {
    const normals = geometry.getAttribute("normal");
    const corners = geometry.getIndex().array;
    const kSame = 0.012; // They are stored in steps of 1/127.
    const differ = (a, b) => [0, 1, 2].some((k) => Math.abs(normals.getComponent(a, k) - normals.getComponent(b, k)) > kSame);
    for (let i = 0; i < corners.length; i += 3) {
        if (differ(corners[i], corners[i + 1]) || differ(corners[i], corners[i + 2])) {
            return true;
        }
    }
    return false;
}

/// What the lines of parts with the same mesh share. `ends` has two numbers of points for each edge. Older pages have none.
export class LineShapes {
    constructor(geometry, ends, isOpen) {
        this.geometry = geometry;
        this.ends = ends ?? [];
        this.isOpen = isOpen;
        this.isRound = Boolean(ends) && hasRoundFaces(geometry);
        geometry.computeBoundingBox();
        geometry.computeBoundingSphere();
        this.edges = new InstancedBufferGeometry();
        this.edges.setAttribute("position", new BufferAttribute(new Float32Array([-1, -1, 0, 1, -1, 0, 1, 1, 0, -1, 1, 0]), 3));
        this.edges.setIndex([0, 1, 2, 0, 2, 3]);
        this.edges.instanceCount = this.ends.length / 2;
        const { array, itemSize } = geometry.getAttribute("position");
        for (const name of ["from", "to"]) {
            this.edges.setAttribute(name, new InstancedBufferAttribute(new array.constructor(this.edges.instanceCount * itemSize), itemSize));
        }
        this.edges.boundingBox = geometry.boundingBox; // three.js would take them from the rectangle.
        this.edges.boundingSphere = geometry.boundingSphere;
        this.follow();
    }

    /// Takes the edges to where the points of the part are now, after it has bent.
    follow() {
        const { array, itemSize } = this.geometry.getAttribute("position");
        ["from", "to"].forEach((name, side) => {
            const attribute = this.edges.getAttribute(name);
            for (let i = 0; i < this.edges.instanceCount; ++i) {
                const point = this.ends[2 * i + side] * itemSize;
                for (let k = 0; k < 3; ++k) {
                    attribute.array[i * itemSize + k] = array[point + k];
                }
            }
            attribute.needsUpdate = true;
        });
    }
}

/// The lines of one part. They belong to its mesh, so they move and vanish with it.
export class PartLines {
    /// `lineSize` is the uniform that all lines share.
    constructor(mesh, shapes, lineSize) {
        this.shapes = shapes;
        const uniforms = { lineSize, color: { value: new Color() }, opacity: { value: 1 } }; // Edges and outline share them.
        const add = (shape, vertexShader, settings) => {
            const lines = new Mesh(shape, new ShaderMaterial({ uniforms, vertexShader, fragmentShader: kColor, ...settings }));
            lines.frustumCulled = mesh.frustumCulled;
            lines.renderOrder = 1; // After the surfaces, which is right for see-through ones
            mesh.add(lines);
            return lines;
        };
        this.edges = add(shapes.edges, kEdgeVertices, {});
        // A thin sheet has to be in front of its own back, or that would cover it. See the C++ file.
        this.outline = shapes.isRound && add(shapes.geometry, kOutlineVertices, { side: BackSide, polygonOffset: shapes.isOpen, polygonOffsetFactor: 2, polygonOffsetUnits: 10 });
    }

    /// Lines for a part of this color. A see-through part has only its edges, because the outline would shine through it.
    paint(color, isSeeThrough) {
        const { uniforms } = this.edges.material;
        uniforms.color.value.copy(lineColorFor(color));
        uniforms.opacity.value = isSeeThrough ? kSeeThroughEdges : 1;
        if (this.edges.material.transparent !== isSeeThrough) {
            this.edges.material.transparent = isSeeThrough;
            this.edges.material.needsUpdate = true;
        }
        if (this.outline) {
            this.outline.visible = !isSeeThrough;
        }
    }
}

/// The width of all lines, for a canvas of this size in pixels of the page. OpenGL counts it as 2 wide and 2 high.
export function sizeOfLines(width, height, into = new Vector2()) {
    return into.set((2 * kWidth) / width, (2 * kWidth) / height);
}
