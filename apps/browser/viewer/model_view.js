/*! three.js, https://threejs.org

The MIT License
Copyright © 2010-2026 three.js authors

Permission is hereby granted, free of charge, to any person obtaining a copy of this software and associated documentation
files (the "Software"), to deal in the Software without restriction, including without limitation the rights to use, copy,
modify, merge, publish, distribute, sublicense, and/or sell copies of the Software, and to permit persons to whom the
Software is furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all copies or substantial portions of the
Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE
WARRANTIES OF MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE AUTHORS OR
COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR
OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE. */
import {
    AmbientLight,
    Box3,
    BufferAttribute,
    BufferGeometry,
    Color,
    DirectionalLight,
    DoubleSide,
    FrontSide,
    Mesh,
    MeshPhongMaterial,
    PerspectiveCamera,
    Raycaster,
    Scene,
    Sphere,
    Spherical,
    SRGBColorSpace,
    Vector2,
    Vector3,
    WebGLRenderer,
} from "three";
import { OrbitControls } from "three/addons/controls/OrbitControls.js";
import { Bend } from "./bending.js";
import { LineShapes, PartLines, sizeOfLines } from "./part_lines.js";

const kVersion = 3; // The newest version of model.js that this viewer knows
const kSelected = [0.12, 0.44, 0.9]; // These numbers are those of src/viewer/src/model_view.cpp.
const kSeeThrough = 0.2;
const kArrivalLength = 0.6;
const kLegTime = 1500; // Milliseconds for the arrival, and for each change of shape, as on the tablet
const kViewAngle = 30; // Degrees
const kFrom = new Vector3(1, -1, 0.8);

async function unpack(text) {
    const packed = Uint8Array.from(atob(text), (letter) => letter.charCodeAt(0));
    const stream = new Blob([packed]).stream().pipeThrough(new DecompressionStream("deflate"));
    return new Response(stream).arrayBuffer();
}

/// The triangles of a mesh, and its edges as two numbers of points for each. Older pages have no edges.
function meshFrom({ start, points, triangles, edges, isOpen }, bytes) {
    const geometry = new BufferGeometry();
    const normals = start + points * 8;
    const corners = normals + points * 4;
    geometry.setAttribute("position", new BufferAttribute(new Uint16Array(bytes, start, points * 4), 4));
    geometry.setAttribute("normal", new BufferAttribute(new Int8Array(bytes, normals, points * 4), 4, true));
    const Index = points <= 65535 ? Uint16Array : Uint32Array;
    geometry.setIndex(new BufferAttribute(new Index(bytes, corners, triangles * 3), 1));
    const lines = corners + triangles * 3 * Index.BYTES_PER_ELEMENT;
    return { geometry, isOpen: Boolean(isOpen), ends: edges === undefined ? undefined : new Index(bytes, lines, edges * 2) };
}

/// A flexible part has a mesh of its own, in millimeters, because its points move.
function flexibleGeometry(geometry, { place, unit, bend }, bytes) {
    const packed = geometry.getAttribute("position");
    const points = new Float32Array(packed.count * 3);
    const normals = new Float32Array(packed.count * 3);
    for (let i = 0; i < packed.count; ++i) {
        for (let k = 0; k < 3; ++k) {
            points[3 * i + k] = place[k] + packed.getComponent(i, k) * unit;
            normals[3 * i + k] = geometry.getAttribute("normal").getComponent(i, k);
        }
    }
    const own = new BufferGeometry();
    own.setAttribute("position", new BufferAttribute(points.slice(), 3));
    own.setAttribute("normal", new BufferAttribute(normals.slice(), 3));
    own.setIndex(geometry.getIndex());
    return { own, shapes: new Bend(bend, bytes, points, normals) };
}

/// Draws the model of an instruction. It draws only after a change, to save the battery of a tablet.
export class ModelView {
    /// Fails when the browser cannot do this. `onLost` is called when it stops working later.
    static async create(canvas, model, onLost) {
        if (model.version > kVersion) {
            throw new Error("The model needs a newer viewer.");
        }
        return new ModelView(canvas, model, await unpack(model.data), onLost);
    }

    constructor(canvas, model, bytes, onLost) {
        this.canvas = canvas;
        this.arrivals = model.arrivals;
        this.legs = model.legs; // Missing when nothing bends
        this.hidden = model.hidden; // These two are missing when all steps show all their parts as usual.
        this.seeThrough = model.seeThrough;
        this.renderer = new WebGLRenderer({ canvas, antialias: true, alpha: true });
        this.scene = new Scene();
        this.camera = new PerspectiveCamera(kViewAngle);
        this.camera.up.set(0, 0, 1);
        this.scene.add(this.camera, new AmbientLight(0xffffff, 0.5));
        for (const [height, strength] of [
            [0, 2.2],
            [2, 1]
        ]) {
            const light = new DirectionalLight(0xffffff, strength); // They move with the camera.
            light.position.set(0, height, 1);
            light.target.position.set(0, 0, 0);
            this.camera.add(light, light.target);
        }

        this.lineSize = { value: sizeOfLines(1, 1) };
        const meshes = model.meshes.map((mesh) => meshFrom(mesh, bytes));
        const shared = meshes.map(({ geometry, ends, isOpen }) => new LineShapes(geometry, ends, isOpen));
        this.parts = model.parts.map((part) => {
            const material = new MeshPhongMaterial({ specular: 0x222222, shininess: 20 });
            material.polygonOffset = true; // A little further away than the lines on them
            material.polygonOffsetFactor = material.polygonOffsetUnits = 2;
            const { geometry, ends, isOpen } = meshes[part.mesh];
            material.side = isOpen ? DoubleSide : FrontSide; // A thin sheet is also seen from its back.
            const bent = part.bend && flexibleGeometry(geometry, part, bytes);
            const mesh = new Mesh(bent?.own ?? geometry, material);
            const place = new Vector3(...(bent ? [0, 0, 0] : part.place));
            mesh.scale.setScalar(bent ? 1 : part.unit);
            mesh.position.copy(place);
            mesh.frustumCulled = !bent; // The box of the mesh is not worked out again when it bends.
            this.scene.add(mesh);
            const lines = new PartLines(mesh, bent ? new LineShapes(bent.own, ends, isOpen) : shared[part.mesh], this.lineSize);
            const color = new Color().setRGB(...part.color, SRGBColorSpace);
            // `home` is where the part belongs at this moment. It is not `place` when a cable has taken the part along.
            return { name: part.name, mesh, lines, color, from: part.from, place, home: place.clone(), side: new Vector3(...part.side), shapes: bent?.shapes };
        });
        this.selected = new Color().setRGB(...kSelected, SRGBColorSpace);
        this.scene.updateMatrixWorld(true);
        this.sphere = new Box3().setFromObject(this.scene).getBoundingSphere(new Sphere());

        this.controls = new OrbitControls(this.camera, canvas);
        this.controls.addEventListener("change", () => this.requestDraw());
        this.controls.addEventListener("start", () => (this.isWhole = false)); // The user has another view now.
        canvas.addEventListener("webglcontextlost", () => {
            this.stop();
            onLost();
        });
        this.resizing = new ResizeObserver(() => this.resize());
        this.resizing.observe(canvas.parentElement);
        this.resize();
        this.fit();
    }

    stop() {
        this.resizing.disconnect();
        this.controls.dispose();
        cancelAnimationFrame(this.drawing);
        cancelAnimationFrame(this.moving);
    }

    resize() {
        const { clientWidth, clientHeight } = this.canvas.parentElement;
        if (clientWidth > 0 && clientHeight > 0) {
            this.renderer.setPixelRatio(Math.min(devicePixelRatio, 2)); // More cannot be seen, and is slow.
            this.renderer.setSize(clientWidth, clientHeight, false);
            sizeOfLines(clientWidth, clientHeight, this.lineSize.value);
            this.camera.aspect = clientWidth / clientHeight;
            this.camera.updateProjectionMatrix();
            if (this.isWhole) {
                this.fit();
            }
            this.requestDraw();
        }
    }

    requestDraw() {
        cancelAnimationFrame(this.drawing);
        this.drawing = requestAnimationFrame(() => this.renderer.render(this.scene, this.camera));
    }

    /// Shows the whole model from the front, right and top.
    fit() {
        const half = (kViewAngle / 2) * (Math.PI / 180);
        const smaller = Math.min(half, Math.atan(Math.tan(half) * this.camera.aspect));
        const distance = this.sphere.radius / Math.sin(smaller);
        this.controls.target.copy(this.sphere.center);
        this.camera.position.copy(kFrom).normalize().multiplyScalar(distance).add(this.sphere.center);
        this.camera.near = distance / 100;
        this.camera.far = distance * 20;
        this.camera.updateProjectionMatrix();
        this.controls.update();
        this.isWhole = true; // Until the user turns it. It still fits when a tablet is turned.
        this.requestDraw();
    }

    /// Shows the parts that are there in this step. Its new ones, those that change their shape, and the connectors on
    /// them are blue.
    showStep(position) {
        const added = new Set(this.arrivals[position]);
        const hidden = new Set(this.hidden?.[position]);
        const seeThrough = new Set(this.seeThrough?.[position]);
        const changing = this.parts.filter((part) => part.shapes?.changesIn(position));
        const carried = new Set(changing.flatMap((part) => part.shapes.carried().map((each) => this.parts[each.part])));
        this.parts.forEach((part, i) => {
            part.mesh.visible = part.from <= position && !hidden.has(i);
            part.isSeeThrough = seeThrough.has(i);
            if (part.mesh.material.transparent !== part.isSeeThrough) {
                part.mesh.material.transparent = part.isSeeThrough;
                part.mesh.material.needsUpdate = true; // Otherwise three.js goes on drawing it as before.
            }
            part.mesh.material.opacity = part.isSeeThrough ? kSeeThrough : 1;
            part.mesh.material.depthWrite = !part.isSeeThrough; // Otherwise it could cover what is in it.
            const isBusy = added.has(i) || changing.includes(part) || carried.has(part);
            part.mesh.material.color.copy(isBusy ? this.selected : part.color);
            part.lines.paint(part.mesh.material.color, part.isSeeThrough);
        });
        this.arriving = [...added].map((i) => this.parts[i]);
        this.position = position;
        this.play();
    }

    /// Whether anything moves in the step that is shown
    get canPlay() {
        return this.arriving.length > 0 || this.parts.some((part) => part.shapes?.changesIn(this.position));
    }

    /// Gives the flexible parts their shapes at this moment of the step, from 0 to 1.
    bend(progress, parts) {
        for (const { mesh, lines, shapes } of parts) {
            const { position, normal } = mesh.geometry.attributes;
            shapes.show(this.position, progress, position.array, normal.array);
            position.needsUpdate = normal.needsUpdate = true;
            lines.shapes.follow();
            for (const { part, turn, shift } of shapes.carried()) {
                const { mesh: stiff, place, home } = this.parts[part];
                stiff.quaternion.set(...turn);
                home.copy(place).applyQuaternion(stiff.quaternion).add(new Vector3(...shift));
                stiff.position.copy(home);
            }
        }
    }

    /// Shows again how the parts of the step arrive and change their shapes, one movement after the other.
    play() {
        cancelAnimationFrame(this.moving);
        for (const part of this.parts) {
            part.home.copy(part.place);
            part.mesh.position.copy(part.place);
            part.mesh.quaternion.identity();
        }
        this.bend(1, this.parts.filter((part) => part.shapes));
        this.requestDraw();
        const bending = this.parts.filter((part) => part.shapes?.changesIn(this.position));
        if (!this.canPlay || matchMedia("(prefers-reduced-motion: reduce)").matches) {
            return;
        }
        const legs = Math.max(1, this.legs?.[this.position] ?? 1);
        const way = kArrivalLength * 2 * this.sphere.radius;
        const start = performance.now();
        const move = (now) => {
            const progress = Math.min(1, Math.max(0, now - start) / (kLegTime * legs));
            const ahead = Math.max(0, 1 - progress * legs); // The parts arrive in the first movement.
            this.bend(progress, bending); // This also moves the parts that go with a cable.
            for (const part of this.arriving) {
                part.mesh.position.copy(part.home).addScaledVector(part.side, way * ahead ** 3);
                if (part.shapes?.isPlug && !part.shapes.steps[this.position]) {
                    const { position } = part.mesh.geometry.attributes;
                    part.shapes.showOnTheWay(part.side.toArray().map((each) => each * way * ahead ** 3), position.array);
                    position.needsUpdate = true;
                    part.lines.shapes.follow();
                }
            }
            this.requestDraw();
            this.isMoving = progress < 1;
            if (this.isMoving) {
                this.moving = requestAnimationFrame(move);
            }
        };
        move(start);
    }

    /// Stops the parts where they are, and draws them at once, so that the canvas can be copied in the same moment.
    /// Gives whether something was moving. Then play() shows it again.
    hold() {
        cancelAnimationFrame(this.moving);
        this.renderer.render(this.scene, this.camera);
        const wasMoving = this.isMoving;
        this.isMoving = false;
        return wasMoving;
    }

    /// The name of the part that is seen at this place of the page, or nothing. A part behind a see-through one comes first.
    partAt(clientX, clientY) {
        const { left, top, width, height } = this.canvas.getBoundingClientRect();
        const x = (clientX - left) / width;
        const y = (clientY - top) / height;
        if (x < 0 || x > 1 || y < 0 || y > 1) {
            return undefined;
        }
        const seen = this.parts.filter((part) => part.mesh.visible);
        for (const { mesh } of seen.filter((part) => part.shapes)) {
            mesh.geometry.computeBoundingBox(); // It may have bent since the last time.
            mesh.geometry.computeBoundingSphere();
        }
        const ray = new Raycaster();
        ray.setFromCamera(new Vector2(2 * x - 1, 1 - 2 * y), this.camera);
        const hits = ray.intersectObjects(seen.map((part) => part.mesh), false).map((hit) => seen.find((part) => part.mesh === hit.object));
        return (hits.find((part) => !part.isSeeThrough) ?? hits[0])?.name;
    }

    // For the keyboard. Lengths are in shares of the height of the view.
    turn(right, down) {
        this.isWhole = false;
        const toZUp = (v) => v.set(v.x, v.z, -v.y); // Spherical has Y up.
        const toYUp = (v) => v.set(v.x, -v.z, v.y);
        const offset = this.camera.position.clone().sub(this.controls.target);
        const place = new Spherical().setFromVector3(toZUp(offset));
        place.theta -= right * Math.PI;
        place.phi -= down * Math.PI;
        this.camera.position.copy(toYUp(offset.setFromSpherical(place.makeSafe()))).add(this.controls.target);
        this.controls.update();
    }

    move(right, down) {
        this.isWhole = false;
        const distance = this.camera.position.distanceTo(this.controls.target);
        const height = 2 * distance * Math.tan((kViewAngle / 2) * (Math.PI / 180));
        const by = new Vector3(-right * height, down * height, 0).applyQuaternion(this.camera.quaternion);
        this.camera.position.add(by);
        this.controls.target.add(by);
        this.controls.update();
    }

    /// Above 1 comes closer.
    zoom(factor) {
        this.isWhole = false;
        this.camera.position.sub(this.controls.target).divideScalar(factor).add(this.controls.target);
        this.controls.update();
    }
}
