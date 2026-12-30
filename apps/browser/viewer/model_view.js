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
    Mesh,
    MeshPhongMaterial,
    PerspectiveCamera,
    Scene,
    Sphere,
    Spherical,
    SRGBColorSpace,
    Vector3,
    WebGLRenderer,
} from "three";
import { OrbitControls } from "three/addons/controls/OrbitControls.js";

const kVersion = 1; // The newest version of model.js that this viewer knows
const kSelected = [0.12, 0.44, 0.9]; // These numbers are those of src/viewer/src/model_view.cpp.
const kArrivalLength = 0.6;
const kArrivalTime = 1500; // Milliseconds, as on the tablet
const kViewAngle = 30; // Degrees
const kFrom = new Vector3(1, -1, 0.8);

async function unpack(text) {
    const packed = Uint8Array.from(atob(text), (letter) => letter.charCodeAt(0));
    const stream = new Blob([packed]).stream().pipeThrough(new DecompressionStream("deflate"));
    return new Response(stream).arrayBuffer();
}

function geometryFrom({ start, points, triangles }, bytes) {
    const geometry = new BufferGeometry();
    const normals = start + points * 8;
    const corners = normals + points * 4;
    geometry.setAttribute("position", new BufferAttribute(new Uint16Array(bytes, start, points * 4), 4));
    geometry.setAttribute("normal", new BufferAttribute(new Int8Array(bytes, normals, points * 4), 4, true));
    const Index = points <= 65535 ? Uint16Array : Uint32Array;
    geometry.setIndex(new BufferAttribute(new Index(bytes, corners, triangles * 3), 1));
    return geometry;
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

        const geometries = model.meshes.map((mesh) => geometryFrom(mesh, bytes));
        this.parts = model.parts.map((part) => {
            const material = new MeshPhongMaterial({ specular: 0x222222, shininess: 20 });
            const mesh = new Mesh(geometries[part.mesh], material);
            mesh.scale.setScalar(part.unit);
            mesh.position.fromArray(part.place);
            this.scene.add(mesh);
            const color = new Color().setRGB(...part.color, SRGBColorSpace);
            return { mesh, color, from: part.from, place: new Vector3(...part.place), side: new Vector3(...part.side) };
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

    /// Shows the parts that are there in this step. Its new ones are blue and arrive.
    showStep(position) {
        const added = new Set(this.arrivals[position]);
        this.parts.forEach((part, i) => {
            part.mesh.visible = part.from <= position;
            part.mesh.material.color.copy(added.has(i) ? this.selected : part.color);
        });
        this.arriving = [...added].map((i) => this.parts[i]);
        this.play();
    }

    /// Shows again how the parts of the step arrive.
    play() {
        cancelAnimationFrame(this.moving);
        for (const part of this.parts) {
            part.mesh.position.copy(part.place);
        }
        this.requestDraw();
        if (this.arriving.length === 0 || matchMedia("(prefers-reduced-motion: reduce)").matches) {
            return;
        }
        const way = kArrivalLength * 2 * this.sphere.radius;
        const start = performance.now();
        const move = (now) => {
            const ahead = Math.max(0, 1 - Math.max(0, now - start) / kArrivalTime);
            for (const part of this.arriving) {
                part.mesh.position.copy(part.place).addScaledVector(part.side, way * ahead ** 3);
            }
            this.requestDraw();
            if (ahead > 0) {
                this.moving = requestAnimationFrame(move);
            }
        };
        move(start);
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
