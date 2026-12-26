"""Package the verified game and its player guide."""

from hashlib import sha256
from io import BytesIO
from zipfile import ZipFile, ZipInfo

from xex import BUILD, PLAYER, PROGRAM, ROOT, release_image


def package(game, guide):
    release_image(game)
    files = {
        PROGRAM.name: game,
        "PLAY.txt": guide,
        "GPL-3.0.txt": (ROOT / "licenses" / "GPL-3.0.txt").read_bytes(),
    }
    buffer = BytesIO()
    # Store the files uncompressed so the ZIP is identical across zlib versions.
    with ZipFile(buffer, "w") as archive:
        for name, data in files.items():
            entry = ZipInfo(name, date_time=(2026, 12, 18, 0, 0, 0))
            entry.create_system = 3
            entry.external_attr = 0o100644 << 16
            archive.writestr(entry, data)
    with ZipFile(buffer) as archive:
        if archive.namelist() != list(files) or any(
            archive.read(name) != data for name, data in files.items()
        ):
            raise ValueError("Player ZIP failed verification")
    return buffer.getvalue()


if __name__ == "__main__":
    result = package(PROGRAM.read_bytes(), (ROOT / "PLAY.txt").read_bytes())
    output = BUILD / PLAYER.name
    output.write_bytes(result)
    sums = "".join(f"{sha256(p.read_bytes()).hexdigest()}  {p.name}\n" for p in (PROGRAM, output))
    (BUILD / "SHA256SUMS").write_bytes(sums.encode("ascii"))
