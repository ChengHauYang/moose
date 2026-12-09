"""Replay accepted HEX8 crystal steps in Python and differentiate the loaded residual."""

import argparse
from pathlib import Path
import numpy as np
from scipy.sparse import coo_matrix
import neml2
import torch
from check_operator import blocks, geometry, read_solution, exodus_arrays


def evaluate(u, old, older, times, model, patches, master, project):
    eye = np.eye(3)
    bulk = []
    phi = []
    angles = []
    grain_angles = np.array([[0, 0, 0], [0.12, -0.07, 0.04], [-0.08, 0.03, 0.14]])
    r = np.zeros_like(u)
    for sides, basis_data, w, n in patches:
        corners = [C @ u[ids] for ids, C in sides]
        F = [
            eye + np.einsum("ai,qaj->qij", c, G)
            for c, (_, G) in zip(corners, basis_data)
        ]
        if len(sides) == 2:
            mid = (F[0] + F[1]) / 2
            L, _, Rt = np.linalg.svd(mid)
            axis = L @ Rt @ n
            area = np.linalg.norm(
                np.linalg.det(mid)[:, None]
                * (np.linalg.inv(mid).transpose(0, 2, 1) @ n),
                axis=1,
            )
            gap = basis_data[1][0] @ corners[1] - basis_data[0][0] @ corners[0]
            traction = (w * area)[:, None] * (
                6e4 * gap + 4e4 * (gap * axis).sum(axis=1)[:, None] * axis
            )
            for sign, (ids, C), (N, _) in zip((-1, 1), sides, basis_data):
                r[ids] += sign * C.T @ (N.T @ traction)
            continue
        F = F[0]
        M = np.average(F, axis=0, weights=w)
        alpha = (
            np.cbrt(np.linalg.det(M) / np.linalg.det(F)) if project else np.ones(len(w))
        )
        ids, C = sides[0]
        phi.append(alpha[:, None, None] * F)
        angles.append(np.tile(grain_angles[int(master[ids[0], 0]) - 1], (len(w), 1)))
        bulk.append((F, M, alpha, basis_data[0][1], w, ids, C))
    x = torch.from_numpy(np.concatenate(phi))
    nq = len(x)
    state = {
        "deformation_gradient": x,
        "orientation": torch.from_numpy(np.concatenate(angles)),
        "t": torch.full((nq,), times[0]),
        "t~1": torch.full((nq,), times[1]),
        "t~2": torch.full((nq,), times[2]),
    }
    for lag, hist in enumerate((old, older), 1):
        if hist is None:
            fp = torch.eye(3).repeat(nq, 1, 1)
            hardening = torch.zeros(nq)
        else:
            fp, hardening = hist
        state[f"plastic_deformation_gradient~{lag}"] = fp
        state[f"tauc~{lag}"] = hardening
    args = [kind(state[key]) for key, kind in model.input_spec.items()]
    out = dict(zip(model.output_spec, model(*args), strict=True))
    fp = out["plastic_deformation_gradient"].data.detach()
    hardening = out["tauc"].data.detach()
    B = torch.linalg.inv(fp)
    P = (x @ B @ out["neml2_stress"].data @ B.mT).detach().numpy()
    start = 0
    for F, M, alpha, G, w, ids, C in bulk:
        p = P[start : start + len(w)]
        if project:
            q = alpha * (p * F).sum(axis=(1, 2)) / 3
            p = alpha[:, None, None] * p - q[:, None, None] * np.linalg.inv(
                F
            ).transpose(0, 2, 1)
            p += np.average(q, weights=w) * np.linalg.inv(M).T
        r[ids] += C.T @ np.einsum("q,qij,qaj->ai", w, p, G)
        start += len(w)
    return r, (fp, hardening)


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("directory", type=Path)
    p.add_argument("--model", type=Path)
    p.add_argument("--unprojected", action="store_true")
    args = p.parse_args()
    base = args.directory
    torch.set_default_dtype(torch.float64)
    torch.set_num_threads(1)
    model = neml2.load_input(str(args.model or base / "multislip.i")).get_model(
        "model_with_pk2_stress"
    )
    dim, masters, patches = geometry(base / "physical.dat")
    left = masters[:, 1] == 0
    right = masters[:, 1] == 1
    free = np.repeat(~(left | right), 3)
    history = [None, None]
    with exodus_arrays(base / "crystal_out.e") as db:
        accepted_times = np.array(db["time_whole"][:])
    assert len(accepted_times) >= 3 and np.all(np.diff(accepted_times) > 0)
    for step in range(1, len(accepted_times)):
        times = accepted_times[[step, step - 1, max(0, step - 2)]]
        u = read_solution(base / "crystal_out.e", dim, masters, step)

        def virtual_work(v):
            return evaluate(
                v, *history, times, model, patches, masters, not args.unprojected
            )

        r, new = virtual_work(u)
        reaction = np.linalg.norm(r[right].sum(axis=0))
        error = np.linalg.norm(r.ravel()[free]) / reaction
        hardening = new[1].max().item()
        print(
            f"step {step}: equilibrium / reaction {error:.3e}, max hardening {hardening:.6g}"
        )
        assert error < 1e-8 and hardening > 0
        if step == len(accepted_times) - 1:
            it = blocks(base / "iterates.m")
            rn = blocks(base / "residual.m")[-2]
            matches = np.isclose(
                it[-1][None, :], u.ravel()[free, None], rtol=1e-11, atol=2e-15
            )
            assert np.all(matches.sum(axis=1) == 1)
            ids = matches.argmax(axis=1)
            assert len(np.unique(ids)) == len(ids)
            v = u.copy()
            v.flat[np.flatnonzero(free)] = it[-2][ids]
            rp = virtual_work(v)[0].ravel()[free]
            relative_r = np.linalg.norm(rp - rn[ids]) / reaction
            i, j, vals = blocks(base / "tangents.m")[-1].T
            K = coo_matrix(
                (vals, (i.astype(int) - 1, j.astype(int) - 1)), shape=(u.size, u.size)
            ).tocsr()[ids][:, ids]
            d = np.zeros_like(u)
            d.flat[np.flatnonzero(free)] = np.random.default_rng(375).normal(
                size=len(ids)
            )
            d /= np.linalg.norm(d)
            # Strains are of order 1e-3. This centered step resolves the active slip update.
            h = 1e-7
            fd = (virtual_work(v + h * d)[0] - virtual_work(v - h * d)[0]).ravel()[
                free
            ] / (2 * h)
            error_j = np.linalg.norm(K @ d.ravel()[free] - fd) / np.linalg.norm(fd)
            print(
                f"loaded residual difference / reaction {relative_r:.3e}, relative algorithmic Jv difference {error_j:.3e}"
            )
            assert relative_r < 1e-8 and error_j < 1e-6
        history = [new, history[0]]


if __name__ == "__main__":
    main()
