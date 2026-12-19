import os
import struct

import torch
from torch import nn

CKPT_PATH = "checkpoint.pt"
OUT_BIN = "nnue_weights.bin"
MAGIC = b"NNUE"
VERSION = 1


def build_model() -> nn.Sequential:
    return nn.Sequential(
        nn.Linear(768, 256),
        nn.ReLU(),
        nn.Linear(256, 1),
    )


def main() -> None:
    if not os.path.isfile(CKPT_PATH):
        raise FileNotFoundError(f"Checkpoint not found :{CKPT_PATH}")

    model = build_model()
    ckpt = torch.load(CKPT_PATH, map_location="cpu")

    model.load_state_dict(ckpt["model_state_dict"])
    model.eval()

    sd = model.state_dict()
    w1 = sd["0.weight"].detach().cpu().numpy().T.astype("<f4", order="C")
    b1 = sd["0.bias"].detach().cpu().numpy().astype("<f4", order="C")
    w2 = sd["2.weight"].detach().cpu().numpy().astype("<f4", order="C")
    b2 = sd["2.bias"].detach().cpu().numpy().astype("<f4", order="C")

    with open(OUT_BIN, "wb") as f:
        f.write(struct.pack("<4sII", MAGIC, VERSION, 0))
        for arr in (w1, b1, w2, b2):
            f.write(arr.tobytes(order="C"))

        sample_x = torch.zeros((1, 768), dtype=torch.float32)
        with torch.no_grad():
            raw_out = float(model(sample_x).item())

        print(
            f"Exported {OUT_BIN} (w1={w1.shape}, b1={b1.shape}, w2={w2.shape}, b2={b2.shape})"
        )
        print(f"Reference raw output on zero input: {raw_out:.8f}")


if __name__ == "__main__":
    main()
