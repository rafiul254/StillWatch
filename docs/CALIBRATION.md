# Calibration
1. Empty tray: read `dist=` and set SENSOR_HEIGHT_CM. Keep at least 5 cm above the highest water.
2. Note `probe=` dry and wet; set PROBE_WET_THRESHOLD between them.
3. SW-420: turn its potentiometer until a tap lights the module LED and a still table does not.
4. BOOT toggles the demo clock (1 s = 1 h). Time to reach 65 depends on temperature and humidity.
5. Weights: keep 0.45/0.25/0.15/0.15 until `ml/calibrate.py` has real field data.
