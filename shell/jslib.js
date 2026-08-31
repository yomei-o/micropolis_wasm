// The only JavaScript in the build, linked with emcc --js-library.
//
// It does four things: report the canvas size, blit the framebuffer, and wire
// the two file buttons to the browser's file picker and download. Everything
// else - drawing, layout, input handling, the simulation - is C++.

addToLibrary({
  $MicropolisShell: {
    canvas: null,
    ctx: null,
    image: null,

    surface: function (width, height) {
      if (!this.canvas) {
        this.canvas = document.getElementById('canvas');
        if (!this.canvas) return null;
        // alpha:false lets the browser skip compositing the page through the
        // canvas, which is measurably cheaper for a full-screen blit.
        this.ctx = this.canvas.getContext('2d', { alpha: false });
      }
      if (!this.image || this.image.width !== width ||
          this.image.height !== height) {
        this.image = this.ctx.createImageData(width, height);
      }
      return this.image;
    },
  },

  js_canvas_width__deps: ['$MicropolisShell'],
  js_canvas_width: function () {
    var c = document.getElementById('canvas');
    return c ? c.width : 0;
  },

  js_canvas_height__deps: ['$MicropolisShell'],
  js_canvas_height: function () {
    var c = document.getElementById('canvas');
    return c ? c.height : 0;
  },

  js_present__deps: ['$MicropolisShell'],
  js_present: function (pixels, width, height) {
    var image = MicropolisShell.surface(width, height);
    if (!image) return;
    // HEAPU8 can be replaced when the wasm memory grows, so the view has to
    // be taken fresh every frame rather than cached.
    image.data.set(HEAPU8.subarray(pixels, pixels + width * height * 4));
    MicropolisShell.ctx.putImageData(image, 0, 0);
  },

  js_request_open_city: function () {
    var input = document.createElement('input');
    input.type = 'file';
    input.accept = '.cty,.CTY';
    input.onchange = function () {
      var file = input.files && input.files[0];
      if (!file) return;
      var reader = new FileReader();
      reader.onload = function () {
        var bytes = new Uint8Array(reader.result);
        var path = '/uploads/' + file.name;
        try { FS.mkdir('/uploads'); } catch (e) { /* already there */ }
        FS.writeFile(path, bytes);
        ccall('micropolis_load_city', null, ['string'], [path]);
      };
      reader.readAsArrayBuffer(file);
    };
    input.click();
  },

  js_request_save_city: function () {
    var path = '/city.cty';
    if (!ccall('micropolis_save_city', 'number', ['string'], [path])) {
      return;
    }
    var bytes = FS.readFile(path);
    var blob = new Blob([bytes], { type: 'application/octet-stream' });
    var url = URL.createObjectURL(blob);
    var a = document.createElement('a');
    a.href = url;
    a.download = 'micropolis.cty';
    document.body.appendChild(a);
    a.click();
    document.body.removeChild(a);
    setTimeout(function () { URL.revokeObjectURL(url); }, 1000);
  },
});
