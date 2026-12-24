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
./compilar.sh
```

The package comes out in `build/chuvafm.fwsc` (the project's first name). Nothing is written to a device.

For the browser version, after that build, with `pip install ziglang`:

```
emulador/compila.sh ../sim/rainfm.wasm
```
