# DPTOIPAD-PRO Mainboard

This repository holds the design files for the DPTOIPAD-PRO mainboard.

The mainboard may come in different hardware versions. Files for each version are kept in their own folder, named after that version's date (a folder like `verxxxx`).

## How to use this repository

This repository only contains the mainboard. To build a working project, you also need the files from a device (model) repository — for example, the repository for a specific iPad model.

1. Open the model repository for your screen or device.
2. Read its notes to find out which mainboard version is compatible. For example, a certain iPad model may work with the `verxxxx` mainboard.
3. Put the two together: the `verxxxx` mainboard files plus the model-specific parts from the model repository make one complete project.

In short: **a dated mainboard version + the model-specific parts = one complete project.**

Version folders may be added, renamed, or reorganized over time, so this page explains the idea rather than naming any specific folder. Always follow the compatibility notes in the model repository.
