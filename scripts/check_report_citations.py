"""Verifica las citas `ruta:linea` de los informes de auditoria.

Los informes (`INFORME_AUDITORIA_J106.md`, `INFORME_AUDITORIA_J60_J6.md`) afirman
cosas sobre el codigo y las respaldan con citas del tipo `JunoVoice.cpp:235` o
`Source/Core/JunoEngine.cpp:240-266`. Cuando el codigo se mueve, la cita sigue
apuntando a una linea que ya no dice lo que el informe afirma, y el error no se
ve. Este script comprueba, para cada cita:

1. Que el fichero existe en el arbol actual. Se acepta la ruta completa
   (`Source/Synth/JunoVoice.cpp`), una ruta parcial (`Core/SynthParams.h`) y el
   nombre suelto (`JunoVoice.cpp`); en este ultimo caso se resuelve por el
   indice del repo y, si hay homonimos, por el simbolo de la cita.
2. Que el rango de lineas existe (no pasa del final del fichero) y no esta
   invertido.
3. Que la linea o lineas citadas contienen alguno de los simbolos que acompannan
   a la cita en su misma fila del informe: los identificadores entre acentos
   graves (`dco.setSawLevel`, `hpfBassBoostGain`) y los literales numericos
   pegados a la cita (**4.0**, **0,514 Hz**). Se comparan por limites de
   identificador, no por subcadena.

Estados de cada cita:

  OK          fichero, rango y simbolo verificados.
  ACEPTADA    cita correcta en la que el nombre del informe no es el
              identificador literal de la linea (id del APVTS aplicado sobre
              otro campo, calibracion que llega al DSP con otro nombre, cuerpo
              de una funcion citada por el nombre de la funcion). No se salta:
              `ACCEPTED` declara que texto tiene que seguir habiendo en el
              rango, asi que si el codigo se mueve la cita vuelve a fallar.
  HISTORICO   cita marcada `*(historico)*` o "version auditada": se comprueba
              fichero y rango, no el simbolo, porque el codigo que describia ya
              no esta.
  EXTERNA     codigo de otro arbol (ABDShared, KR-106/FM-106, junox, JUCE) o
              documento externo; se cuenta pero no se comprueba.
  AVISO       la cita no lleva ningun simbolo comprobable (diagramas ASCII o
              filas cuyo identificador vive en el codigo con otro nombre). No
              hace fallar la comprobacion, pero queda contado.
  FALLO       no resuelve a ningun fichero, el rango se sale del fichero o esta
              invertido, el homonimo es ambiguo, o ninguna de las lineas
              contiene el simbolo citado.

Codigos de salida: 0 si todo resuelve, 1 si alguna cita falla, 2 si un informe
no existe. Los avisos no hacen fallar.

Uso:
    python scripts/check_report_citations.py
    python scripts/check_report_citations.py --verbose
    python scripts/check_report_citations.py INFORME_AUDITORIA_J106.md

No compila ni ejecuta el plugin: es analisis estatico del texto y del arbol.
"""
import argparse
import os
import re
import sys

REPO = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))

DEFAULT_REPORTS = ("INFORME_AUDITORIA_J106.md", "INFORME_AUDITORIA_J60_J6.md")

# Ficheros que cuentan como codigo/documento citable. El orden de las
# extensiones importa: las mas largas van antes para que `hpp` no se lea como
# `h` seguido de `pp`.
EXTENSIONS = (
    "cpp", "hpp", "hxx", "cc", "hh", "c", "h", "md", "json", "csv", "py",
    "mjs", "js", "ts", "html", "css", "txt", "cmake", "bat", "sh",
)
EXTENSIONS_RE = "|".join(EXTENSIONS)

CITATION_RE = re.compile(
    r"(?<![\w./\\-])"
    r"(?P<path>(?:[A-Za-z0-9_.\-]+/)*[A-Za-z0-9_\-]+\."
    r"(?:" + EXTENSIONS_RE + r"))"
    r":(?P<first>\d+)(?:-(?P<last>\d+))?"
    r"(?P<more>(?:,\d+(?:-\d+)?)*)"
)

# Solo se indexa codigo del proyecto; el resto son arboles de construccion,
# referencias de terceros o copias historicas, y no deben resolver un nombre
# suelto.
SKIP_DIRS = {
    ".git", ".freebuff", ".idea", ".vscode", "__pycache__", "node_modules",
    "JUCE", "_deprecated", "JUNO106",
}
SKIP_DIR_PREFIXES = ("build", "cmake-build")

# Codigo que existe pero no en este repositorio. Se compara con la ruta tal
# como la escribe el informe. Cada entrada tiene que ser un arbol concreto:
# nada de comodines que tapen ficheros del repo que hayan cambiado de nombre
# (esos deben fallar).
EXTERNAL_PATHS = (
    "ABDShared/",            # modulo compartido, repo hermano
    "_RESOURCES/",           # fuentes de referencia KR-106 / FM-106
    "JUCE/",                 # framework
    "sc-plugin/",            # plugin de referencia junox
    "src/junox/",            # motor junox de referencia
    "firmware/",             # firmware FM-106 de referencia
    "juno6/",                # fuente de referencia del J6
)

# Nombres sueltos que, si no resuelven en el indice, son de esos mismos arboles
# externos o de JUCE. Se listan uno a uno, con el origen, para que anadir uno
# sea una decision consciente y no un comodin.
EXTERNAL_NAMES = {
    "DspJunoHPF.h": "ABDShared/Code/DspCore",
    "JunoBbdProfile.h": "ABDShared/Code/DspEffects/profiles",
    "ArpeggiatorJuno.h": "ABDShared/Code/SynthCore",
    "KR106Voice.h": "_RESOURCES KR-106",
    "KR106_HPF.h": "_RESOURCES KR-106",
    "KR106LFO.h": "_RESOURCES KR-106",
    "KR106Chorus.h": "_RESOURCES KR-106",
    "KR106Oscillators.h": "_RESOURCES KR-106",
    "juce_AudioProcessorValueTreeState.cpp": "JUCE",
    "LFOWithEnvelope.hpp": "fuente de referencia junox",
    "Juno60DCO.hpp": "fuente de referencia junox",
    "Juno60Envelope.hpp": "fuente de referencia junox",
    "JunoLfoProfile.h": "fuente de referencia junox",
    "Scheduler.h": "fuente de referencia junox",
    # Documentos citados por los informes como referencia externa (la nota de
    # metodo del J106 lo dice): no estan en `docs/`, que solo guarda imagenes.
    "docs/ADSR_SPEC.md": "documentacion externa",
    "docs/DSP_ARCHITECTURE.md": "documentacion externa",
    "docs/CHORUS_SPEC.md": "documentacion externa",
}

HISTORICAL_MARK = re.compile(r"hist[oó]ric|versi[oó]n auditada|ya no existe", re.I)

# Palabras que no son simbolos aunque vayan entre acentos graves: castellano
# corriente del informe, estados de la tabla y nombres de modelo.
STOPWORDS = {
    "a", "al", "algo", "alta", "alto", "baja", "bajo", "cada", "como", "con",
    "control", "correcta", "correcto", "cuando", "de", "del", "desde", "destino",
    "donde", "dos", "el", "en", "entre", "es", "esa", "ese", "eso", "esta",
    "estado", "estan", "este", "esto", "estos", "extra", "fila", "hasta", "hay",
    "la", "las", "linea", "los", "mal", "mas", "media", "menos", "modelo", "muy",
    "no", "nota", "otra", "otro", "para", "parcial", "pero", "por", "que", "rango",
    "se", "segun", "si", "sin", "sino", "sobre", "son", "su", "sus", "todo",
    "tres", "una", "uno", "unos", "valor", "y", "ya", "cierto", "confirmar",
    "muerto", "muerta", "ok", "historico", "auditada", "version", "fuente",
    "verificado", "medido", "medida", "aprox", "extra", "extras",
}

IDENT_RE = re.compile(
    r"[A-Za-z_][A-Za-z0-9_]*(?:::[A-Za-z_][A-Za-z0-9_]*)*(?:\.[A-Za-z_][A-Za-z0-9_]*)*"
)
BOLD_RE = re.compile(r"\*\*([^*\n]{1,120})\*\*")
# Los informes escriben los decimales con coma (0,513); el codigo con punto.
NUMBER_IN_TEXT_RE = re.compile(r"(?<![\w.])(\d+[.,]\d+)(?![\w.])")

# Citas correctas en las que el nombre que usa el informe no es el identificador
# literal de la linea: el id del APVTS se aplica sobre otro campo, la
# calibracion llega al DSP con otro nombre, o se cita el cuerpo de una funcion
# por el nombre de la funcion. En vez de saltarselas se afirma cual es el
# identificador que de verdad tiene que seguir estando: si el codigo se mueve,
# la cita sigue fallando. Formato:
#   (informe, cita tal cual) -> (textos a encontrar en el rango, motivo)
ACCEPTED = {
    ("INFORME_AUDITORIA_J106.md", "ChorusBBD.cpp:13-14"): (
        ("calFilterCutoff",),
        "cita el cuerpo de prepare(); el corte entra como calFilterCutoff"),
    ("INFORME_AUDITORIA_J106.md", "JunoVoice.cpp:544-545"): (
        ("unisonStereoWidth",),
        "el id APVTS `unisonWidth` se aplica sobre params.unisonStereoWidth"),
    ("INFORME_AUDITORIA_J106.md", "JunoVoice.cpp:110-113"): (
        ("detuneSemitones",),
        "el detune se aplica como detuneSemitones"),
    ("INFORME_AUDITORIA_J106.md", "SynthParams.h:111-112"): (
        ("kChorusDelayMs",),
        "el valor real de los retardos llega por JunoConstants::kChorusDelayMs"),
    ("INFORME_AUDITORIA_J60_J6.md", "JunoVCF.cpp:112-114"): (
        ("envRange",),
        "la calibracion `vcfEnvRange` llega al DSP como parametro envRange"),
    ("INFORME_AUDITORIA_J60_J6.md", "Source/Core/JunoEngine.cpp:331-332"): (
        ("desactiva",),
        "la cita es al comentario literal; se afirma que el texto sigue ahi"),
    ("INFORME_AUDITORIA_J60_J6.md", "JunoLfoProfile.h:9-10"): (
        ("0,14", "21,1"),
        "la cita es al comentario del shim: el circuito del J6 es 0,14-21,1 Hz"),
    ("INFORME_AUDITORIA_J106.md", "ANALISIS_KR106.md:381,706"): (
        ("0.514", "3.30"),
        "la cita respalda los valores (0,514 Hz de LFO y 3,30 ms de retardo)"),
}


def iter_sources():
    """Rutas relativas (con `/`) de los ficheros citables del proyecto."""
    for dirpath, dirnames, filenames in os.walk(REPO):
        dirnames[:] = sorted(
            d for d in dirnames
            if d not in SKIP_DIRS and not d.startswith(SKIP_DIR_PREFIXES)
        )
        for name in filenames:
            if name.rsplit(".", 1)[-1].lower() not in EXTENSIONS:
                continue
            full = os.path.join(dirpath, name)
            yield os.path.relpath(full, REPO).replace(os.sep, "/")


class Repo:
    def __init__(self):
        self.index = list(iter_sources())
        self._lines = {}
        self._vocab = {}

    def lines(self, rel):
        if rel not in self._lines:
            with open(os.path.join(REPO, rel), encoding="utf-8", errors="replace") as f:
                self._lines[rel] = f.read().splitlines()
        return self._lines[rel]

    def vocab(self, rel):
        """Identificadores que existen de verdad en el fichero citado."""
        if rel not in self._vocab:
            found = set()
            for line in self.lines(rel):
                for token in IDENT_RE.findall(line):
                    found.update(re.split(r"::|\.", token))
            self._vocab[rel] = found
        return self._vocab[rel]

    def resolve(self, cited):
        """Candidatos del repo para una ruta citada."""
        cited = cited.replace("\\", "/")
        direct = cited[2:] if cited.startswith("./") else cited
        if os.path.isfile(os.path.join(REPO, direct)):
            return [direct]
        suffix = "/" + direct
        return sorted(rel for rel in self.index if rel == direct or rel.endswith(suffix))


def is_external(cited):
    norm = cited.replace("\\", "/")
    if norm.startswith(EXTERNAL_PATHS):
        return True
    return norm in EXTERNAL_NAMES or norm.rsplit("/", 1)[-1] in EXTERNAL_NAMES


def segments(match):
    """(primera, ultima) de la cita y de las continuaciones `,N-M`."""
    out = [(int(match.group("first")),
            int(match.group("last") or match.group("first")))]
    for extra in re.findall(r"\d+(?:-\d+)?", match.group("more") or ""):
        a, _, b = extra.partition("-")
        out.append((int(a), int(b or a)))
    return out


def line_span(text, start, end):
    """Linea del informe que contiene la cita.

    La unidad es la fila de tabla / frase entera y no la celda: en las tablas
    el simbolo suele estar en la primera columna y la cita en la ultima.
    """
    left = text.rfind("\n", 0, start)
    right = text.find("\n", end)
    return left + 1, right if right != -1 else len(text)


def code_spans(text, lo, hi):
    """Contenidos entre acentos graves dentro de [lo, hi).

    Se emparejan dentro de la linea, no en la ventana recortada: emparejar en
    una ventana que empieza a media cita convierte prosa en "simbolo".
    """
    spans = []
    pos = lo
    while True:
        a = text.find("`", pos, hi)
        if a == -1:
            break
        b = text.find("`", a + 1, hi)
        if b == -1:
            break
        spans.append((a, b + 1, text[a + 1:b]))
        pos = b + 1
    return spans


def symbols_in(span):
    found = set()
    for token in IDENT_RE.findall(span):
        parts = re.split(r"::|\.", token)
        for part in parts:
            low = part.lower()
            if len(part) < 3 or low in STOPWORDS:
                continue
            if CITATION_RE.match("x/" + part + ":1"):
                continue
            if re.fullmatch(r"[A-Z]{2,6}", part) or re.fullmatch(r"J\d{2,3}", part):
                continue
            found.add(part)
    return found


FILE_REF_RE = re.compile(
    r"[A-Za-z0-9_./\-]+\.(?:" + EXTENSIONS_RE + r")"
)
NUMBER_RE = re.compile(r"(?<![\w.])(\d+\.\d+)(?![\w.])")


def candidates_for(text, match):
    """Simbolos (y literales) que el informe asocia a esta cita concreta."""
    lo, hi = line_span(text, match.start(), match.end())
    others = [m for m in CITATION_RE.finditer(text, lo, hi)]
    inner = (match.start() - lo, match.end() - lo)
    cands = set()
    for a, b, span in code_spans(text, lo, hi):
        # Ni la propia cita ni las demas citas ni las rutas de fichero (un
        # `JunoVoice.cpp` suelto no es el simbolo de la cita) aportan simbolos.
        # El span incluye los acentos graves, asi que se compara por solape.
        if any(m.start() < b and a < m.end() for m in others):
            continue
        if FILE_REF_RE.fullmatch(span.strip()) or CITATION_RE.fullmatch(span.strip()):
            continue
        cands |= symbols_in(span)
        # Los numeros solo cuentan si estan pegados a la cita: los de otra
        # columna de la tabla describen otra cosa (folleto vs circuito).
        if b >= inner[0] - 80 and a <= inner[1] + 80:
            cands |= {n.replace(",", ".") for n in NUMBER_IN_TEXT_RE.findall(span)}
    # De la negrita solo se toman literales numericos (**4.0**, **0,514 Hz**):
    # el resto de la negrita es enfasis narrativo, no codigo.
    for m in BOLD_RE.finditer(text[lo:hi]):
        span = m.group(1)
        # Solo negrita que es un valor (**4.0**, **0,514 Hz**), no una frase
        # con un numero dentro (**x2,3 a mitad de mando**).
        words = re.findall(r"[A-Za-zÁÉÍÓÚÜÑáéíóúüñ]{3,}", span)
        if len(words) > 1:
            continue
        if m.end() >= inner[0] - 80 and m.start() <= inner[1] + 80:
            cands |= {n.replace(",", ".")
                      for n in NUMBER_IN_TEXT_RE.findall(span)}
    # Simbolos sin acentos graves: identificadores con `_` o `::` en la celda.
    plain = FILE_REF_RE.sub(" ", CITATION_RE.sub(" ", text[lo:hi]))
    for token in IDENT_RE.findall(plain):
        if "_" in token or "::" in token:
            cands |= symbols_in(token)
    return cands


def contains_symbol(lines, lo, hi, symbol):
    if NUMBER_RE.fullmatch(symbol):
        # `4.0` en el informe es `4.0f` en el codigo.
        pattern = re.compile(
            r"(?<![\d.])" + re.escape(symbol) + r"f?(?![\d.])")
    elif symbol.endswith("_"):
        # `GET_MODEL_*` se cita como prefijo: el identificador real es
        # GET_MODEL_DCO, que continua con letras despues del guion bajo.
        pattern = re.compile(r"(?<![A-Za-z0-9_])" + re.escape(symbol))
    else:
        pattern = re.compile(
            r"(?<![A-Za-z0-9_])" + re.escape(symbol) + r"(?![A-Za-z0-9_])")
    return any(pattern.search(line) for line in lines[lo - 1:hi])


def check_citation(repo, report, text, md_line, match):
    cited = match.group("path")
    segs = segments(match)

    resolved = repo.resolve(cited)
    if not resolved:
        if is_external(cited):
            return "EXTERNA", "codigo externo al repo (%s)" % cited
        if HISTORICAL_MARK.search(md_line):
            return "HISTORICO_SIN_FICHERO", "cita historica a fichero inexistente"
        return "FALLO", "no resuelve a ningun fichero del repo"

    historical = bool(HISTORICAL_MARK.search(md_line))
    cands = candidates_for(text, match)

    # Con homonimos, el simbolo decide; si no decide, la cita es ambigua y hay
    # que escribir la ruta completa en el informe.
    if len(resolved) > 1 and cands:
        hits = []
        for rel in resolved:
            content = repo.lines(rel)
            local = {c for c in cands if c in repo.vocab(rel)}
            if any(1 <= lo <= len(content) and 1 <= hi <= len(content)
                   and any(contains_symbol(content, lo, hi, s) for s in local)
                   for lo, hi in segs):
                hits.append(rel)
        if len(hits) == 1:
            resolved = hits
        elif len(hits) > 1:
            return "FALLO", "ambigua: %s contienen el simbolo" % ", ".join(hits)
    if len(resolved) > 1:
        return "FALLO", "ambigua: %d ficheros con ese nombre (%s)" % (
            len(resolved), ", ".join(resolved))

    rel = resolved[0]
    content = repo.lines(rel)

    # Un candidato que no existe como identificador en el fichero citado no es
    # un simbolo de codigo: es prosa del informe ("profundidad", "bloques").
    vocab = repo.vocab(rel)
    cands = {c for c in cands
             if c in vocab
             or NUMBER_RE.fullmatch(c)
             # `GET_MODEL_*` es un prefijo: vale si el fichero define alguno.
             or (c.endswith("_") and any(v.startswith(c) for v in vocab))}
    for lo, hi in segs:
        if lo > hi:
            return "FALLO", "%s: rango invertido %d-%d" % (rel, lo, hi)
        if hi > len(content):
            return "FALLO", "%s:%d-%d fuera del fichero (%d lineas)" % (
                rel, lo, hi, len(content))

    if historical:
        return "HISTORICO", rel

    accepted = ACCEPTED.get((report, match.group(0)))
    if accepted:
        expected, reason = accepted
        for lo, hi in segs:
            for want in expected:
                if any(want in line for line in content[lo - 1:hi]):
                    return "ACEPTADA", reason
        return "FALLO", (
            "la excepcion aceptada ya no se cumple: %s:%s no contiene %s"
            % (rel, ",".join("%d-%d" % s for s in segs), " / ".join(expected)))

    if not cands:
        return "AVISO", "%s: la cita no nombra ningun simbolo comprobable" % rel

    for lo, hi in segs:
        for symbol in cands:
            if contains_symbol(content, lo, hi, symbol):
                return "OK", rel
    return "FALLO", "%s:%s no contiene ninguno de: %s" % (
        rel, ",".join("%d-%d" % s for s in segs), ", ".join(sorted(cands)))


def line_at(text, position):
    """(numero de linea 1-based, texto de esa linea) en `position`."""
    number = text.count("\n", 0, position) + 1
    start = text.rfind("\n", 0, position) + 1
    end = text.find("\n", position)
    if end == -1:
        end = len(text)
    return number, text[start:end].rstrip("\r")


def check_report(path, repo, verbose):
    with open(path, encoding="utf-8", errors="replace") as f:
        text = f.read()

    counts = {}
    failures = []
    notes = []

    report = os.path.basename(path)
    for match in CITATION_RE.finditer(text):
        line_no, md_line = line_at(text, match.start())
        status, detail = check_citation(repo, report, text, md_line, match)
        counts[status] = counts.get(status, 0) + 1
        if status == "FALLO":
            failures.append((line_no, match.group(0), detail))
        elif status in ("AVISO", "HISTORICO_SIN_FICHERO"):
            notes.append((line_no, match.group(0), detail))
        if verbose and status != "OK":
            print("  %-20s %s:%d  %s -- %s" % (
                status, report, line_no, match.group(0), detail))

    print("%s: %d citas -> %s" % (
        os.path.basename(path),
        sum(counts.values()),
        ", ".join("%s=%d" % kv for kv in sorted(counts.items()))))
    for line_no, citation, detail in failures:
        print("  FALLO  linea %d: %s -- %s" % (line_no, citation, detail))
    for line_no, citation, detail in notes:
        print("  aviso  linea %d: %s -- %s" % (line_no, citation, detail))
    return failures


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("reports", nargs="*", default=list(DEFAULT_REPORTS),
                        help="informes a comprobar (por defecto los dos de auditoria)")
    parser.add_argument("-v", "--verbose", action="store_true",
                        help="lista tambien historicas, externas y avisos")
    args = parser.parse_args()

    reports = args.reports or list(DEFAULT_REPORTS)
    repo = Repo()
    total = []
    for name in reports:
        path = name if os.path.isabs(name) else os.path.join(REPO, name)
        if not os.path.isfile(path):
            print("informe no encontrado:", name)
            return 2
        total.extend(check_report(path, repo, args.verbose))

    print()
    if total:
        print("%d citas sin resolver" % len(total))
        return 1
    print("TODAS LAS CITAS RESUELVEN")
    return 0


if __name__ == "__main__":
    sys.exit(main())
