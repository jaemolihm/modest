"""DownfoldingProjector.delta_P_k: the projector derivative read from dft_input/delta_proj_mat.

The converter archive LaVO3-Pnma-t2g has four V atoms with non-trivial rot_mat R_a and
t2g shells (dim 3) padded to 5 in proj_mat. Copies of it with a delta_proj_mat added are
loaded with one_body_elements_from_dft_converter and checked against:

1. delta_proj_mat[:, :, i] = c_i proj_mat  =>  delta_P_k[:, :, i] = c_i P_k, with the default
   loader options (any local-basis rotation applied to P_k applies to delta_P_k).
2. random delta_proj_mat, no Hloc0 rotation:
   delta_P_k[k, s, i, (a, m), nu] = sum_m' conj(R_a[m', m]) delta_proj_mat[k, s, i, a, m', nu],
   with R_a the nearest unitary matrix of rot_mat[a] (as the loader uses), checked on P_k too.
3. the archive without delta_proj_mat: delta_P_k is None.
"""
import shutil

import numpy as np
from h5 import HDFArchive

import triqs_modest as modest

REF = "LaVO3-Pnma-t2g.ref.h5"
N_DELTA = 2


def copy_with_delta(name, make_delta):
    """Copy the reference archive to `name` and write dft_input/delta_proj_mat = make_delta(proj_mat)."""
    shutil.copy(REF, name)
    with HDFArchive(name, "a") as ar:
        dft_input = ar["dft_input"]
        proj_mat = np.asarray(dft_input["proj_mat"])
        rot_mat = [np.asarray(R) for R in dft_input["rot_mat"]]
        delta = make_delta(proj_mat)
        dft_input["delta_proj_mat"] = delta
        ar["dft_input"] = dft_input
    return proj_mat, rot_mat, delta


def nearest_unitary(R):
    u, _, vh = np.linalg.svd(R)
    return u @ vh


def rotate_and_embed(R_list, X):
    """X[..., a, m', nu] -> concatenate_a (R_a^dag X[..., a, :dim_a, nu]) along the orbital axis."""
    blocks = [np.einsum("pm,...pn->...mn", R.conj(), X[..., a, :R.shape[0], :]) for a, R in enumerate(R_list)]
    return np.concatenate(blocks, axis=-2)


shutil.copy(f"../c++/ref_data/{REF}", REF)

# 1. delta_proj_mat[:, :, i] = c_i proj_mat, default loader options
coefficients = np.array([0.7, -0.3 + 1.1j])
copy_with_delta("scaled.h5", lambda proj_mat: coefficients[None, None, :, None, None, None] * proj_mat[:, :, None])
_, obe = modest.one_body_elements_from_dft_converter("scaled.h5")
delta_P_k = obe.P.delta_P_k
P_k = obe.P.P_k
assert delta_P_k.shape == (P_k.shape[0], P_k.shape[1], N_DELTA) + P_k.shape[2:], delta_P_k.shape
for i, c in enumerate(coefficients):
    assert np.allclose(delta_P_k[:, :, i], c * P_k, rtol=0, atol=1e-12 * np.abs(P_k).max())

# 2. random delta_proj_mat, R_a^dag applied per atom
rng = np.random.default_rng(1)
proj_mat, rot_mat, delta = copy_with_delta(
    "random.h5", lambda proj_mat: rng.normal(size=proj_mat.shape[:2] + (N_DELTA,) + proj_mat.shape[2:]) + 1j *
    rng.normal(size=proj_mat.shape[:2] + (N_DELTA,) + proj_mat.shape[2:]))
_, obe = modest.one_body_elements_from_dft_converter("random.h5", threshold=-1.0, diagonalize_hloc=False)
R_unitary = [nearest_unitary(R) for R in rot_mat]
assert max(np.abs(R - np.eye(R.shape[0])).max() for R in R_unitary) > 0.5
assert np.allclose(obe.P.P_k, rotate_and_embed(R_unitary, proj_mat), rtol=0, atol=1e-12)
assert np.allclose(obe.P.delta_P_k, rotate_and_embed(R_unitary, delta), rtol=0, atol=1e-12)

# 3. no delta_proj_mat
_, obe = modest.one_body_elements_from_dft_converter(REF)
assert obe.P.delta_P_k is None
