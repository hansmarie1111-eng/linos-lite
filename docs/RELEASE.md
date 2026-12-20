# Releasing LinOS-Lite

## First public release (v1.0.0)

### 1. Create the GitHub repository

- https://github.com/new → name `linos-lite` (or your preference), choose
  public/private. Do **not** let GitHub initialize it (no README/gitignore):
  this repo already has both.
- Optionally set the default branch to `master` to match the local repo.

### 2. Push the code

From the repo root:

```sh
git remote add origin git@github.com:YOUR-USER/linos-lite.git
# or: git remote add origin https://github.com/YOUR-USER/linos-lite.git
git push -u origin master
```

The local tag `v1.0.0` travels with the release step below.

### 3. Create the release assets

```sh
make bundle          # -> linos-lite-src.tar.gz (whole repo incl. dist/ artifacts)
```

Upload these as release assets (GitHub's upload dialog rejects `.img` and
`.tar.gz` — package them as ZIP):

- `linos-lite-src-vX.Y.Z.zip` (source tarball, includes the prebuilt `dist/` images)
- `linos-lite-images-vX.Y.Z.zip` (both raw MBR images, names preserved inside)

```sh
make bundle
Compress-Archive linos-lite-src.tar.gz linos-lite-src-v1.0.0.zip
Compress-Archive dist/linos-lite.img dist/linos-lite-usb.img linos-lite-images-v1.0.0.zip
```

### 4. Publish the release

GitHub web: **Releases → Draft a new release → target `v1.0.0`**, paste the
notes below, attach the three assets, **Publish**.

Or with the GitHub CLI (no web UI needed):

```sh
gh release create v1.0.0 linos-lite-src-v1.0.0.zip linos-lite-images-v1.0.0.zip \
  --title "v1.0.0 - first public build" --generate-notes
```

### Release notes (v1.0.0)

```
First public build of LinOS-Lite: a freestanding x86_64 hobby OS that boots
from a raw MBR image (VGA + COM1), with bitmap PMM, 4-level paging, in-RAM
VFS + shell, and a cooperative scheduler. Deterministic build: repeated
clean builds produce byte-identical images.

Quick test (no QEMU, no admin, Python 3 + `pip install --user unicorn` only):
    python3 tools/selftest.py      # Windows: py -3 tools\selftest.py

Full rebuild + test gate:
    ./run-tests.sh                 # Linux/macOS (native ELF pipeline)
    .\run-tests.ps1               # Windows (MSYS2, PE pipeline)

Real BIOS/QEMU boot (container, no host QEMU/admin needed):
    py -3 tools/test_docker.py dist/linos-lite.img tools/test_input.txt

Flash the USB image:  dd if=dist/linos-lite-usb.img of=/dev/sdX bs=1M conv=fsync

Expected SHA256 (deterministic build, v1.0.0):
    dist/linos-lite.img      fa52b87764dd7c6c29459cb792e20a3c23be2c0cc755df2913d7acdb0934b9f3
    dist/linos-lite-usb.img  61cfa0f282150ae2c7fa44f2db6ff12868caad42953be12d56acad5fe305c3d3
```

## Future releases

1. Bump the version string in `src/kmain.c` (`LinOS-Lite X.Y (M6)`) and
   `README.md`.
2. `make clean && make && make test && make selftest` must all pass.
3. `git add -A && git commit -m "vX.Y.Z - <summary>"`.
4. `git tag -a vX.Y.Z -m "vX.Y.Z - <summary>"`.
5. `git push origin master --tags`.
6. `make bundle`, repack as ZIPs (GitHub rejects `.img`/`.tar.gz` uploads),
   then publish the release with the source + images ZIPs as assets; update
   the SHA256 block in the notes for the new deterministic images.
