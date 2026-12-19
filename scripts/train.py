import os
import time

import numpy as np
import torch
from torch import nn
from torch.utils.data import DataLoader, Dataset

ckpt_path = "checkpoint.pt"
device = torch.device("cuda" if torch.cuda.is_available() else "cpu")

RECORD_DTYPE = np.dtype(
    [
        ("occupancies", "<u8"),
        ("pieces", "u1", (16)),
        ("score", "<i2"),
        ("result", "u1"),
        ("extra", "u1", (5)),
    ]
)


class BinaryRecordDataset(Dataset):
    def __init__(self, path):
        self.data = np.memmap(path, dtype=RECORD_DTYPE, mode="r")

    def __len__(self):
        return len(self.data)

    def __getitem__(self, idx):
        rec = self.data[idx]

        features = self._decode_features(rec["occupancies"], rec["pieces"])
        cp = torch.tensor([float(rec["score"])], dtype=torch.float32)
        result = torch.tensor([float(rec["result"])], dtype=torch.float32)

        return features, cp, result

    def _decode_features(self, occ, pieces):
        n_pieces: int = 0
        tensor = torch.zeros(768, dtype=torch.float32)
        for sq in range(64):
            is_occupied: bool = (occ >> sq) & 1
            if not is_occupied:
                continue
            bytes_val: int = int(pieces[n_pieces // 2])
            piece: int = (
                (bytes_val >> 4) & 0x0F if (n_pieces & 1) == 0 else bytes_val & 0x0F
            )

            n_pieces += 1

            index: int = piece * 64 + sq
            tensor[index] = 1.0
        return tensor


def save_checkpoint(
    path: str,
    epoch: int,
    step: int,
    model: torch.nn.Module,
    optimizer: torch.optim.Optimizer,
    loss: float,
) -> None:
    tmp_path = f"{path}.tmp"
    payload = {
        "epoch": epoch,
        "step": step,
        "model_state_dict": model.state_dict(),
        "optimizer_state_dict": optimizer.state_dict(),
        "loss": float(loss),
    }
    torch.save(payload, tmp_path)
    os.replace(tmp_path, path)


def main():
    dataset = BinaryRecordDataset("selfplay_data/games.bin")
    loader = DataLoader(
        dataset,
        batch_size=1024,
        shuffle=True,
        num_workers=4 if os.name != "nt" else 0,
        pin_memory=(device.type == "cuda"),
    )

    model = nn.Sequential(
        nn.Linear(768, 256),
        nn.ReLU(),
        nn.Linear(256, 1),
    ).to(device)

    criterion = nn.MSELoss()
    optimiser = torch.optim.Adam(model.parameters(), lr=1e-4)

    epochs = 4
    total_samples = 0

    start_epoch = 0
    if os.path.exists(ckpt_path):
        ckpt = torch.load(ckpt_path, map_location=device)
        model.load_state_dict(ckpt["model_state_dict"])
        optimiser.load_state_dict(ckpt["optimizer_state_dict"])
        start_epoch = ckpt.get("epoch", 0)
        print(f"Resumed from {ckpt_path} at epoch {start_epoch}")

    log_every = 5000  # ~10% of an epoch at batch_size=1024 on 50M rows

    for epoch in range(start_epoch, epochs):
        model.train()
        total_loss = 0.0
        window_loss = 0.0
        window_samples = 0
        total_samples = 0
        t0 = time.perf_counter()

        for step, (features, cp, result) in enumerate(loader, start=1):
            features = features.to(device, non_blocking=True)
            cp = cp.to(device, non_blocking=True)
            result = result.to(device, non_blocking=True)

            target = 0.5 * torch.sigmoid(cp / 400) + 0.5 * result

            optimiser.zero_grad()
            preds = torch.sigmoid(model(features) / 400)
            loss = criterion(preds, target)
            loss.backward()
            optimiser.step()

            batch_size = features.size(0)
            loss_val = loss.item()
            total_loss += loss_val * batch_size
            window_loss += loss_val * batch_size
            window_samples += batch_size
            total_samples += batch_size

            if step % log_every == 0 or step == len(loader):
                dt = max(time.perf_counter() - t0, 1e-6)
                pos_per_sec = window_samples / dt
                win_avg = window_loss / max(window_samples, 1)
                print(
                    f"Epoch {epoch + 1:02d} | Step {step}/{len(loader)} "
                    f"| Loss: {win_avg:.6f} | {pos_per_sec:,.0f} pos/s",
                    flush=True,
                )
                window_loss = 0.0
                window_samples = 0
                t0 = time.perf_counter()
                save_checkpoint("checkpoint.pt", epoch, step, model, optimiser, loss)


if __name__ == "__main__":
    main()
