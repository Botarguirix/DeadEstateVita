"""Convierte los videos de tu copia de Dead Estate al formato que reproduce la PS Vita (H.264 640x368 y AAC).

Uso: python -I tools/videos.py "<carpeta del juego>" <carpeta de salida>
La carpeta de salida se copia a la Vita como ux0:data/deadestate/videos. Necesita ffmpeg en el PATH.
Los videos son del juego: no se publican ni se reparten.
"""
import pathlib
import subprocess
import sys


def main():
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    origen, destino = pathlib.Path(sys.argv[1]), pathlib.Path(sys.argv[2])
    videos = sorted(origen.glob("*.mp4"))
    if not videos:
        sys.exit(f"No hay videos .mp4 en {origen}")
    destino.mkdir(parents=True, exist_ok=True)
    for v in videos:
        fuera = destino / v.name
        if fuera.exists():
            continue
        parcial = destino / (v.stem + ".parcial.mp4")
        # 640x368 (multiplos de 16, lo que pide el decodificador): el juego lo estira a la pantalla y recupera el 16:9
        subprocess.run(["ffmpeg", "-v", "error", "-y", "-i", str(v), "-map", "0:v:0", "-map", "0:a:0?",
                        "-vf", "scale=640:368,setsar=1", "-c:v", "libx264", "-profile:v", "main", "-level", "3.1",
                        "-pix_fmt", "yuv420p", "-preset", "slow", "-crf", "24", "-maxrate", "2M", "-bufsize", "4M",
                        "-refs", "2", "-bf", "0", "-c:a", "aac", "-b:a", "128k", "-ar", "48000", "-ac", "2",
                        "-movflags", "+faststart", "-threads", "2", str(parcial)], check=True)
        parcial.replace(fuera)
        print(f"{v.name}: {v.stat().st_size / 1048576:.1f} -> {fuera.stat().st_size / 1048576:.1f} MB", flush=True)


if __name__ == "__main__":
    main()
