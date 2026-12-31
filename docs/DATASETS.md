# Datasets (verify each link and licence before use, then fill the table)
| Source | URL | Licence | Clips used |
|---|---|---|---|
| Mukundarajan et al. (Abuzz), eLife 2017 | | | |
| Open global mosquito sound dataset, Scientific Data 2026 | | | |
| MosquitoSong+ / MosquitoSound, PLOS ONE 2024 | | | |
| Own fan/traffic/TV noise | recorded by team | own | |

## Training (Edge Impulse)
1. Put WAVs in `ml/raw/<label>/` and noise in `ml/noise/`, run `python prepare.py`.
2. New Edge Impulse project named **stillwatch**; upload `data/train` as training, `data/test` as testing (label from filename).
3. Impulse: window 1000 ms, stride 500 ms, 16 kHz; MFE 64 filters, 100-1000 Hz; 1D CNN; int8.
4. Record confusion matrix, per-class F1, latency, RAM. Test the snr0/5/10 folders.
5. Deployment: Arduino library; unzip into `firmware/lib/`; rebuild.
