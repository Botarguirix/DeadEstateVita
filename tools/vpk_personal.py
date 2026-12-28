"""Hace TU VPK personal de Dead Estate desde tu copia de Steam: comprueba la version, convierte los datos y compila.

Uso:  python tools/vpk_personal.py "<carpeta de Dead Estate>" [opciones]
  --arte FONDO ICONO LOGO CARGA   LiveArea con tus imagenes (960x544, 128x128, logo con transparencia, 960x544). Necesita Pillow
  --videos                        convierte tambien los videos (necesita ffmpeg)
  --deconv RUTA                   usa un deconv.exe ya descargado en vez de compilarlo
  --sin-datos                     solo compila el VPK (los datos ya estan convertidos)

Necesita VitaSDK (variable VITASDK) con vitaGL, CMake y Ninja. Para compilar deconv, MSYS2 ucrt64.
Todo sale en build/personal/. Nada de lo que genera se publica ni se reparte.

Atajos de velocidad: si existen work/nativo/nativas.cpp y suelos.inc (reescrituras propias de eventos del juego,
que NO estan en este repositorio) entran en el VPK. Sin ellos sale igual que el publico y va mas lento; el programa lo dice.
"""
import argparse
import hashlib
import os
import pathlib
import shutil
import subprocess
import sys

RAIZ = pathlib.Path(__file__).resolve().parent.parent
SALIDA = RAIZ / "build" / "personal"
SHA_DATA = "038a636ce7d1b3d677a4ff5a317f5f522bf5cc31d86b0024a601ea0d2e4d119e"


def corre(*orden, env=None):
    print(">", " ".join(str(x) for x in orden), flush=True)
    if subprocess.run([str(x) for x in orden], env=env, cwd=RAIZ).returncode:
        sys.exit("Fallo el paso anterior; no se ha generado el VPK.")


def busca(nombre, env):
    ruta = shutil.which(nombre, path=env["PATH"])
    if not ruta:
        sys.exit(f"Falta {nombre} en el PATH.")
    return ruta


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("juego", type=pathlib.Path)
    p.add_argument("--arte", nargs=4, metavar=("FONDO", "ICONO", "LOGO", "CARGA"))
    p.add_argument("--videos", action="store_true")
    p.add_argument("--deconv", type=pathlib.Path)
    p.add_argument("--sin-datos", action="store_true")
    a = p.parse_args()

    data = a.juego / "data.win"
    if not data.is_file():
        sys.exit(f"No encuentro {data}")
    h = hashlib.sha256()
    with data.open("rb") as f:
        for trozo in iter(lambda: f.read(1 << 20), b""):
            h.update(trozo)
    if h.hexdigest() != SHA_DATA:
        sys.exit("Tu data.win no es la version admitida (Steam, build 19883523). No sigo.")

    sdk = os.environ.get("VITASDK")
    if not sdk or not (pathlib.Path(sdk) / "share" / "vita.toolchain.cmake").is_file():
        sys.exit("Define la variable VITASDK con la carpeta de tu VitaSDK.")
    env = dict(os.environ)
    extra = [str(pathlib.Path(sdk) / "bin")]
    if os.path.isdir("C:/msys64/ucrt64/bin"):
        extra.append("C:/msys64/ucrt64/bin")
    env["PATH"] = os.pathsep.join(extra + [env.get("PATH", "")])
    cmake = busca("cmake", env)
    busca("ninja", env)

    if a.arte:
        corre(sys.executable, "tools/make_livearea_personal.py", *[pathlib.Path(x).resolve() for x in a.arte], env=env)

    if not a.sin_datos:
        deconv = a.deconv.resolve() if a.deconv else None
        if not deconv:
            corre(cmake, "-S", "motor", "-B", SALIDA / "pc", "-G", "Ninja", env=env)
            corre(cmake, "--build", SALIDA / "pc", "--target", "deconv", env=env)
            deconv = SALIDA / "pc" / "deconv.exe"
        corre(deconv, a.juego.resolve(), SALIDA / "datos", env=env)
        if a.videos:
            corre(sys.executable, "-I", "tools/videos.py", a.juego.resolve(), SALIDA / "videos", env=env)

    nativas = RAIZ / "work" / "nativo"
    con_nativas = (nativas / "nativas.cpp").is_file()
    if con_nativas and not (nativas / "suelos.inc").is_file():
        sys.exit("Hay nativas.cpp pero falta suelos.inc en work/nativo.")
    corre(cmake, "-S", "motor", "-B", SALIDA / "vita", "-G", "Ninja",
          f"-DCMAKE_TOOLCHAIN_FILE={pathlib.Path(sdk).as_posix()}/share/vita.toolchain.cmake", env=env)
    corre(cmake, "--build", SALIDA / "vita", env=env)
    vpk = SALIDA / "DeadEstate-personal.vpk"
    shutil.copyfile(SALIDA / "vita" / "devita.vpk", vpk)

    print()
    print(f"VPK: {vpk}")
    print("Atajos de velocidad:", "SI (work/nativo)" if con_nativas else "NO: faltan work/nativo/nativas.cpp y suelos.inc; ira mas lento")
    print(f"Copia {SALIDA / 'datos'} a ux0:data/deadestate/datos/ e instala el VPK con VitaShell.")


if __name__ == "__main__":
    main()
