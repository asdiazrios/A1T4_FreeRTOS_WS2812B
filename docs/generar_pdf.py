"""
Genera docs/A1T4_Documentacion.pdf a partir de README.md.

Uso (desde la carpeta del proyecto):
    python docs/generar_pdf.py

Requisitos: Python 3 (solo biblioteca estándar) y Microsoft Edge o Google
Chrome instalados. No necesita pandoc ni paquetes de pip.

Capturas: reemplaza en README.md cada línea "[CAPTURA: ...]" por una imagen,
por ejemplo  ![platformio.ini con las librerías](docs/capturas/platformio_ini.png)
y vuelve a ejecutar el script.
"""
import html
import os
import re
import subprocess
import sys
import tempfile
from pathlib import Path

# ---------------- Datos de la portada (edítalos aquí) ----------------
PORTADA = {
    "alumna": "Ana Shanty Diaz Rios",
    "institucion": "Instituto Tecnológico de Nuevo León (ITNL)",
    "carrera": "Ingeniería en Sistemas Computacionales",
    "materia": "[NOMBRE DE LA MATERIA]",
    "actividad": "A1T4 · Práctica: ambientes de programación usando un RTOS",
    "titulo": "Animación WS2812B con FreeRTOS en STM32 (Blue Pill)",
    "lugar_fecha": "Juárez, Nuevo León · 3 de diciembre de 2026",
}

ROOT = Path(__file__).resolve().parent.parent
README = ROOT / "README.md"
OUT_HTML = ROOT / "docs" / "A1T4_Documentacion.html"
OUT_PDF = ROOT / "docs" / "A1T4_Documentacion.pdf"


def inline(text: str) -> str:
    """Convierte el formato en línea de Markdown a HTML."""
    codes = []

    def keep_code(m):
        codes.append(html.escape(m.group(1)))
        return f"\x00{len(codes) - 1}\x00"

    text = re.sub(r"`([^`]+)`", keep_code, text)
    text = html.escape(text, quote=False)
    text = re.sub(r"!\[([^\]]*)\]\(([^)]+)\)",
                  lambda m: f'<img alt="{m.group(1)}" src="{(ROOT / m.group(2)).as_uri()}">', text)
    text = re.sub(r"\[([^\]]+)\]\((https?://[^)]+)\)", r'<a href="\2">\1</a>', text)
    text = re.sub(r"(?<![\"=])(https?://[^\s<)]+)", r'<a href="\1">\1</a>', text)
    text = re.sub(r"\*\*(.+?)\*\*", r"<strong>\1</strong>", text)
    text = re.sub(r"(?<![\w*])\*(?!\s)(.+?)(?<!\s)\*(?![\w*])", r"<em>\1</em>", text)
    return re.sub(r"\x00(\d+)\x00", lambda m: f"<code>{codes[int(m.group(1))]}</code>", text)


def md_to_html(md: str) -> str:
    lines = md.splitlines()
    out, i = [], 0
    while i < len(lines):
        line = lines[i]
        s = line.strip()
        if s.startswith("```"):                                   # bloque de código
            lang = s[3:].strip()
            i += 1
            buf = []
            while i < len(lines) and not lines[i].strip().startswith("```"):
                buf.append(lines[i])
                i += 1
            i += 1
            out.append(f'<pre class="{lang}"><code>{html.escape(chr(10).join(buf))}</code></pre>')
            continue
        if not s:
            i += 1
            continue
        m = re.match(r"^(#{1,4})\s+(.*)", s)
        if m:                                                      # encabezado
            n = len(m.group(1))
            out.append(f"<h{n}>{inline(m.group(2))}</h{n}>")
            i += 1
            continue
        if re.match(r"^\[CAPTURA:.*\]$", s):                      # lugar para captura
            out.append(f'<div class="captura">{html.escape(s)}</div>')
            i += 1
            continue
        if s.startswith("|"):                                      # tabla
            rows = []
            while i < len(lines) and lines[i].strip().startswith("|"):
                rows.append([c.strip() for c in lines[i].strip().strip("|").split("|")])
                i += 1
            head, body = rows[0], [r for r in rows[1:] if not re.match(r"^:?-+:?$", r[0])]
            t = "<table><thead><tr>" + "".join(f"<th>{inline(c)}</th>" for c in head) + "</tr></thead><tbody>"
            t += "".join("<tr>" + "".join(f"<td>{inline(c)}</td>" for c in r) + "</tr>" for r in body)
            out.append(t + "</tbody></table>")
            continue
        if re.match(r"^(\d+\.|-)\s", s):                           # listas (2 niveles)
            ordered = bool(re.match(r"^\d+\.", s))
            tag = "ol" if ordered else "ul"
            items = []
            while i < len(lines) and lines[i].strip() and (
                    re.match(r"^(\d+\.|-)\s", lines[i].strip()) or lines[i].startswith("  ")):
                l = lines[i]
                if l.startswith("  ") and items:
                    items[-1][1].append(re.sub(r"^(\d+\.|-)\s+", "", l.strip()))
                else:
                    items.append([re.sub(r"^(\d+\.|-)\s+", "", l.strip()), []])
                i += 1
            h = f"<{tag}>"
            for text, subs in items:
                h += f"<li>{inline(text)}"
                if subs:
                    h += "<ul>" + "".join(f"<li>{inline(x)}</li>" for x in subs) + "</ul>"
                h += "</li>"
            out.append(h + f"</{tag}>")
            continue
        buf = []                                                   # párrafo
        while i < len(lines) and lines[i].strip() and not re.match(
                r"^(#{1,4}\s|```|\||(\d+\.|-)\s|\[CAPTURA:)", lines[i].strip()):
            buf.append(lines[i].strip())
            i += 1
        out.append(f"<p>{inline(' '.join(buf))}</p>")
    return "\n".join(out)


CSS = """
@page { size: Letter; margin: 22mm 20mm 20mm 20mm; }
:root { --ink:#1d2229; --muted:#5b6573; --line:#dfe3e8; --accent:#2f6f8f; --soft:#f5f7f9; }
* { box-sizing: border-box; }
body { font-family: "Segoe UI", system-ui, sans-serif; color: var(--ink);
       font-size: 10.5pt; line-height: 1.55; margin: 0; background: #fff; }
.portada { height: 235mm; display: flex; flex-direction: column; justify-content: space-between;
           page-break-after: always; padding: 10mm 0 0 0; }
.portada .inst { font-size: 11pt; color: var(--muted); letter-spacing: .04em; text-transform: uppercase; }
.portada .barra { width: 48px; height: 4px; background: var(--accent); margin: 18mm 0 8mm; }
.portada h1 { font-size: 26pt; line-height: 1.2; margin: 0 0 6mm; border: 0; font-weight: 600; }
.portada .act { font-size: 13pt; color: var(--accent); }
.portada dl { display: grid; grid-template-columns: 32mm 1fr; gap: 3mm 6mm; margin: 0; font-size: 10.5pt; }
.portada dt { color: var(--muted); }
.portada dd { margin: 0; }
h1 { font-size: 18pt; font-weight: 600; margin: 0 0 4mm; }
h2 { font-size: 14pt; font-weight: 600; margin: 9mm 0 3mm; padding-bottom: 1.5mm;
     border-bottom: 1px solid var(--line); page-break-after: avoid; }
h3 { font-size: 11.5pt; font-weight: 600; margin: 6mm 0 2mm; color: var(--accent); page-break-after: avoid; }
p { margin: 0 0 3mm; }
ul, ol { margin: 0 0 3mm; padding-left: 6mm; }
li { margin: 0 0 1mm; }
code { font-family: Consolas, "Cascadia Mono", monospace; font-size: 9pt;
       background: var(--soft); padding: .5px 4px; border-radius: 3px; }
pre { background: var(--soft); border: 1px solid var(--line); border-radius: 4px;
      padding: 3mm 4mm; font-size: 8.6pt; line-height: 1.45; white-space: pre-wrap;
      page-break-inside: avoid; margin: 0 0 4mm; }
pre code { background: none; padding: 0; font-size: inherit; }
table { border-collapse: collapse; width: 100%; margin: 0 0 4mm; font-size: 9.5pt; page-break-inside: avoid; }
th, td { border-bottom: 1px solid var(--line); padding: 1.6mm 2mm; text-align: left; vertical-align: top; }
th { font-weight: 600; border-bottom: 1.5px solid var(--ink); }
a { color: var(--accent); text-decoration: none; }
img { max-width: 100%; display: block; margin: 2mm auto 4mm; border: 1px solid var(--line); }
.captura { border: 1.5px dashed #b8c0ca; border-radius: 4px; color: var(--muted);
           padding: 8mm 4mm; text-align: center; font-size: 9.5pt; margin: 0 0 4mm; }
"""


def build_html() -> str:
    md = README.read_text(encoding="utf-8")
    md = re.sub(r"\A\s*# [^\n]*\n", "", md)  # el título ya está en la portada
    body = md_to_html(md)
    p = PORTADA
    portada = f"""
<section class="portada">
  <div>
    <div class="inst">{p['institucion']}<br>{p['carrera']}</div>
    <div class="barra"></div>
    <h1>{p['titulo']}</h1>
    <div class="act">{p['actividad']}</div>
  </div>
  <dl>
    <dt>Alumna</dt><dd>{p['alumna']}</dd>
    <dt>Materia</dt><dd>{p['materia']}</dd>
    <dt>Actividad</dt><dd>A1T4 (25 %)</dd>
    <dt>Lugar y fecha</dt><dd>{p['lugar_fecha']}</dd>
  </dl>
</section>"""
    return (f'<!doctype html><html lang="es"><head><meta charset="utf-8">'
            f"<title>A1T4 Documentación</title><style>{CSS}</style></head>"
            f"<body>{portada}<main>{body}</main></body></html>")


def find_browser():
    candidates = [
        r"C:\Program Files\Google\Chrome\Application\chrome.exe",
        r"C:\Program Files (x86)\Microsoft\Edge\Application\msedge.exe",
        r"C:\Program Files\Microsoft\Edge\Application\msedge.exe",
    ]
    return next((c for c in candidates if os.path.exists(c)), None)


def main():
    OUT_HTML.write_text(build_html(), encoding="utf-8")
    browser = find_browser()
    if not browser:
        sys.exit("No se encontró Edge ni Chrome. Abre el HTML y usa Imprimir -> Guardar como PDF.")
    if OUT_PDF.exists():
        OUT_PDF.unlink()
    # Perfil temporal propio: evita que Edge se "una" a una ventana ya abierta.
    with tempfile.TemporaryDirectory(ignore_cleanup_errors=True) as profile:
        subprocess.run([browser, "--headless=new", "--disable-gpu", "--no-pdf-header-footer",
                        "--no-first-run", f"--user-data-dir={profile}",
                        f"--print-to-pdf={OUT_PDF}", OUT_HTML.as_uri()],
                       stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, timeout=120)
    if not OUT_PDF.exists():
        sys.exit("El navegador no generó el PDF. Abre el HTML y usa Imprimir -> Guardar como PDF.")
    print(f"PDF generado: {OUT_PDF}")


if __name__ == "__main__":
    main()
