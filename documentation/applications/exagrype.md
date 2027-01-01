# ExaGRyPE

ExaGRyPE is the ExaHyPE application for numerical relativity. It solves the first-order CCZ4
formulation of the Einstein equations. Run the gauge wave with the finite-volume, the ADER-DG or the
Runge-Kutta DG solver. All three call the same CCZ4 operators in `MaxEigenvalue.cpph`,
`NonconservativeProduct.cpph` and `SourceTerm.cpph`.

```bash
cd applications/exagrype/gauge-wave
python3 gauge_wave.py --solver rkdg --degrees-of-freedom 4 --grid-levels 2
```

| Option | Effect |
|---|---|
| `--solver` | `fv`, `aderdg` (default) or `rkdg` |
| `--degrees-of-freedom` | Nodes per axis of a cell, or volumes per axis of a patch with `fv`, 9 by default |
| `-l`, `--grid-levels` | The level of a regular grid |
| `-lmin`, `--min-grid-levels`, `-lmax`, `--max-grid-levels` | The coarsest and the finest level |
| `-et`, `--end-time` | The end time, 0.5 by default |

Select the build of the libraries with the environment variable `PEANO_BUILD_DIR`.

The gauge wave is empty, flat space in coordinates that oscillate along the x-axis. Its exact solution is
known at every time:

$$
ds^2 = -H \, dt^2 + H \, dx^2 + dy^2 + dz^2, \qquad H = 1 - 0.1 \sin(2 \pi (x - t))
$$

## Unknowns

The unknowns form these groups:

```text
{
  "gamma_tilde": exahype2.SymmetricMatrix(3),
  "A_tilde": exahype2.SymmetricMatrix(3),
  "theta": 1,
  "gamma_hat": 3,
  "alpha": 1,
  "beta": 3,
  "b": 3,
  "grad_alpha": 3,
  "grad_beta": (3, 3),
  "grad_gamma_tilde": (3, exahype2.SymmetricMatrix(3)),
  "K": 1,
  "phi": 1,
  "grad_phi": 3,
}
```

The entries are:

- $\tilde{\gamma}_{ij}$: Conformal metric, stored as
  $(xx,yy,zz,xy,xz,yz)$.
- $\tilde{A}_{ij}$: Traceless extrinsic curvature, stored as
  $(xx,yy,zz,xy,xz,yz)$.
- $\Theta$: Temporal component of the Z4 vector.
- $\hat{\Gamma}^i$: Conformal connection functions, the conformal Christoffel symbols traced
  with the conformal metric, together with the spatial Z4 contribution, stored as $(x,y,z)$.
- $\alpha$: Lapse.
- $\beta^i$: Shift vector, stored as $(x,y,z)$.
- $b^i$: Gamma-driver auxiliary vector, stored as $(x,y,z)$.
- `grad_alpha`: The first derivatives of the lapse,
  $A_i = \partial_i \alpha$, stored as $(x,y,z)$.
- `grad_beta`: The first derivatives of the shift,
  $B_{ij} = \partial_i \beta^j$, stored as
  $(xx,xy,xz,yx,yy,yz,zx,zy,zz)$.
- `grad_gamma_tilde`: Half the first derivatives of the conformal metric,
  $D_{kij} = \tfrac{1}{2} \partial_k \tilde{\gamma}_{ij}$, grouped by
  the axis of the derivative:
  $x:(xx,yy,zz,xy,xz,yz)$,
  $y:(xx,yy,zz,xy,xz,yz)$,
  $z:(xx,yy,zz,xy,xz,yz)$.
- $K$: Trace of the extrinsic curvature.
- $\phi$: Conformal factor
  $\phi = (\det \gamma_{ij})^{-1/6}$. The conformal metric
  $\tilde{\gamma}_{ij} = \phi^2 \gamma_{ij}$ then has unit determinant.
- `grad_phi`: The first derivatives of the conformal factor,
  $P_i = \partial_i \phi$, stored as $(x,y,z)$.

The state vector stores them at these indices:

```text
[0]  gamma_tilde_xx   [1]  gamma_tilde_yy   [2]  gamma_tilde_zz
[3]  gamma_tilde_xy   [4]  gamma_tilde_xz   [5]  gamma_tilde_yz
[6]  A_tilde_xx       [7]  A_tilde_yy       [8]  A_tilde_zz
[9]  A_tilde_xy       [10] A_tilde_xz       [11] A_tilde_yz
[12] theta
[13] gamma_hat_x      [14] gamma_hat_y      [15] gamma_hat_z
[16] alpha
[17] beta_x           [18] beta_y           [19] beta_z
[20] b_x              [21] b_y              [22] b_z
[23] A_x              [24] A_y              [25] A_z
[26] B_xx             [27] B_xy             [28] B_xz
[29] B_yx             [30] B_yy             [31] B_yz
[32] B_zx             [33] B_zy             [34] B_zz
[35] D_x_xx           [36] D_x_yy           [37] D_x_zz
[38] D_x_xy           [39] D_x_xz           [40] D_x_yz
[41] D_y_xx           [42] D_y_yy           [43] D_y_zz
[44] D_y_xy           [45] D_y_xz           [46] D_y_yz
[47] D_z_xx           [48] D_z_yy           [49] D_z_zz
[50] D_z_xy           [51] D_z_xz           [52] D_z_yz
[53] K
[54] phi
[55] P_x              [56] P_y              [57] P_z
```
