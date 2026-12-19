Synthetic lossless WebP sprite sheets, generated locally from solid RGB cells.
No third-party pet artwork is included. Every column and row has a distinct
color so cropping regressions can be detected. Each cell is 192 by 208 pixels;
the sheets contain eight columns and nine (v1) or eleven (v2) rows.
Generation used the locally available cwebp encoder. Running the tests requires
only the committed fixtures and the macOS frameworks already used by the suite.
