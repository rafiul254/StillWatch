"""raw/<label>/*.wav -> data/{train,test,test_snr0,test_snr5,test_snr10}/ for Edge Impulse.
Split is by RECORDING, so windows of one file never appear in both train and test.
Labels: aedes_aegypti_f aedes_albopictus_f culex_f male background. Noise clips: noise/*.wav"""
import hashlib, pathlib, random
from math import gcd
import numpy as np
from scipy.io import wavfile
from scipy.signal import resample_poly

SR = 16000
ROOT = pathlib.Path(__file__).parent


def load(p):
    sr, x = wavfile.read(p)
    scale = np.iinfo(x.dtype).max if x.dtype.kind == "i" else 1.0
    x = x.astype(np.float32) / scale
    if x.ndim > 1:
        x = x.mean(axis=1)
    g = gcd(sr, SR)
    return resample_poly(x, SR // g, sr // g) if sr != SR else x


def mix(x, noise, snr):
    n = np.resize(np.roll(noise, random.randrange(len(noise))), len(x))
    gain = np.sqrt(np.mean(x**2) / (np.mean(n**2) + 1e-12) / 10 ** (snr / 10))
    return x + gain * n


def save(split, label, name, x):
    d = ROOT / "data" / split
    d.mkdir(parents=True, exist_ok=True)
    wavfile.write(d / f"{label}.{name}.wav", SR, (np.clip(x, -1, 1) * 32767).astype(np.int16))


def main():
    random.seed(1)
    noises = [load(p) for p in sorted((ROOT / "noise").glob("*.wav"))]
    for label_dir in sorted((ROOT / "raw").iterdir()):
        files = sorted(label_dir.glob("*.wav"), key=lambda p: hashlib.md5(p.name.encode()).hexdigest())
        cut = max(1, round(len(files) * 0.2))
        for i, f in enumerate(files):
            x, split = load(f), "test" if i < cut else "train"
            for k, start in enumerate(range(0, len(x) - SR + 1, SR // 2)):
                w, name = x[start:start + SR], f"{f.stem}_{k}"
                save(split, label_dir.name, name, w)
                if noises and label_dir.name != "background":
                    if split == "train":
                        save(split, label_dir.name, name + "_n", mix(w, random.choice(noises), random.choice([0, 5, 10])))
                    else:
                        for snr in (0, 5, 10):
                            save(f"test_snr{snr}", label_dir.name, name, mix(w, noises[0], snr))
        print(label_dir.name, len(files), "recordings,", cut, "held out")


if __name__ == "__main__":
    main()
