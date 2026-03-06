## PNG to BMP Converter

A lightweight tool that converts **PNG files to BMP format** with **no external dependencies**.

### Notes

* The project **only supports**:

  * PNG images with **Grayscale color type** and **8-bit depth**
  * PNG images with **Truecolor color type**
* The following PNG formats are **not supported**:

  * Images with an **alpha channel**
  * **Indexed color** images

The project includes a **minimal built-in implementation of zlib decompression**, so no external libraries are required.

### Usage

**Convert an image and save it locally:**

```
png2bmp C:\png\file\path C:\out\file\path
```

**Convert an image and display it in a window:**

```
png2bmp C:\png\file\path
```

### NOTE

**I don't know why converting non-grayscale images will cause garbled code, but it works normally for 8-bit grayscale images.**
