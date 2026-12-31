/// The colors, the font and the text size that the author chose. Without them, the style has the standard look.
export function applyLook({ font, textPercent, colors }) {
    const style = document.documentElement.style;
    for (const [name, color] of Object.entries(colors)) {
        style.setProperty("--" + name, color);
    }
    style.setProperty("--text", textPercent / 100);
    if (font) {
        style.setProperty("--font", '"' + CSS.escape(font) + '"');
    }
}
