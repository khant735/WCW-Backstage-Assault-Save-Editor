# Save icon filtering

The native dashboard's Save icon panel now has a **Filtering...** button below
the existing 128 x 128 display. It opens a modal Win32 dialog with a live
8x preview of the original 16 x 16 memory-card icon and three modes:

- Nearest Neighbour (default): exact pixel replication.
- Bilinear: four-sample interpolation.
- Bicubic: sixteen-sample Catmull-Rom interpolation, using the previous prototype's cubic kernel.

Both displays share the same read-only CPU renderer. The selected mode is
applied to each decoded animation frame and to the prototype preview as
well; a single 250 ms dashboard timer advances the frame. GDI displays the
already-scaled pixels at 1:1 without an extra stretch/filter. Transparent
palette entries are composited onto the Windows window background prior to
interpolation.

Changing a radio button updates the dialog and dashboard immediately. Apply
persists the option (per Windows user, registry
HKCU\Software\WCWBackstageAssault\SaveEditor, DWORD SaveIconFilter, 0/1/2).
Cancel or close restores the previous selection. The preference is available
even if no save is loaded; missing or invalid registry values default to
Nearest Neighbour. The icon palette, frame data, CRCs and original save file
are not modified.

The new save_icon_filter CTest verifies all three modes with synthetic one-,
two- and three-frame saves, exact nearest blocks, native-size output,
different bilinear and cubic edge values, transparency, invalid preference
fallback and byte preservation. On Windows it also exercises actual registry
write/read and invalid-value fallback using a temporary isolated test key.
Visual Win32 inspection remains a separate manual check.
