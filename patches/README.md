# Changes to the vendored engine

`engine/` is upstream MicropolisCore's `packages/micropolis-engine` at commit
69ccf87, byte for byte, with exactly one change, kept here as a readable diff.

## 0001 - do not construct a std::string from NULL

`Micropolis::loadScenario` opens with

```c++
std::string name = NULL;
std::string fname = NULL;
```

Constructing a `std::string` from a null pointer is undefined behaviour, and
libc++ does not survive it: loading any scenario aborted the wasm module before
this port could draw its first frame. Clang warns about it (`-Wnonnull`), and
both variables are assigned a real value a few lines later, so the initialisers
are simply removed.

Upstream never hit it because their TypeScript front end loads scenarios by
filename through `loadCity` rather than through `loadScenario`.

## 0002 - initialise pointer members in the constructor

Ten raw pointers in `Micropolis` are read before anything assigns them:

* `initMapArrays()`, called from the constructor itself, allocates the world
  only `if (!mapBase)`, and the same for `mopBase`;
* `setCallback()` opens with `if (callback != NULL) delete callback;`;
* `destroyMapArrays()` frees the six history arrays and `miscHist` on the same
  `!= NULL` test.

None of them is in the constructor's initialiser list, and `init()` - which
does null `cellSrc`, `cellDst` and `spriteList` - runs later. Upstream gets
away with it because their JavaScript binding constructs the simulator before
anything has used the heap, and fresh wasm pages read as zero. This port loads
the tile artwork first, which dirties the heap, so `!mapBase` was false, `map`
pointed into a stale allocation, and `clearMap()` faulted with `memory access
out of bounds` before the first frame.

The patch sets all ten to NULL at the top of the constructor. Nothing else
changes, and the JavaScript bindings behave exactly as before.
