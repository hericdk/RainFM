# Building RainFM

You need Python 3 with Pillow, Node.js, Docker (on macOS; Linux x86-64 runs the toolchain natively), and:

- the JieLi toolchain: `tools/get_toolchain.sh` installs it in `~/.jieli/toolchain`
- three files of the JieLi AC79 SDK (Apache-2.0):

  ```
  git clone --depth 1 --branch AC79NN_SDK_V1.2.1_2023-12-13 \
      https://gitee.com/Jieli-Tech/fw-AC79_AIoT_SDK.git ~/fw-AC79_AIoT_SDK
  ```

`JIELI_TOOLCHAIN` and `AC79_SDK` point to other folders, and `PYTHON` to another Python.

```
./compilar.sh                                  # FM-1, Portuguese
./compilar.sh --idioma en                      # FM-1, English
./compilar.sh --placa smk37                    # SMK-37 PRO, Portuguese
./compilar.sh --idioma en --placa smk37        # SMK-37 PRO, English
```

The package comes out in `build/rainfm-1.22-<device>-<language>.fwsc`. Nothing is written to a device. The build date (UTC) goes into the file. The English texts are in `idiomas/`.

For the browser version, after that build, with `pip install ziglang`:

```
emulador/compila.sh ../sim/rainfm-pt.wasm
emulador/compila.sh --idioma en ../sim/rainfm-en.wasm      # after ./compilar.sh --idioma en
```

`tests/` is here because the English build and the SMK-37 PRO emulator use it. Some of the tests compare with older builds that are not in this repository.
