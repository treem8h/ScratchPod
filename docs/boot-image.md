# Boot artwork

The boot screen loads `/.echo/boot.rgb565` from the SD card. The build writes
it to `sd-card/.echo/boot.rgb565` in the package and the flasher copies it.
ScratchPod ships an all-black image, so the player starts with no logo or
text; replace the file to show your own artwork.

The image is 240 × 320 pixels, little-endian RGB565 (153,600 bytes). The boot
renderer reads it into the existing strip buffer and fades it in from black.
Missing, unreadable or incorrectly sized artwork falls back to the built-in splash (empty on the Neo).

The packaging script regenerates it from `assets/boot.png` with
`tools/build_boot_image.py`. Keep replacement source images at a 3:4 aspect ratio.
