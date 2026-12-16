#include "./charge_update_case.hpp"

// Reference N_k = diag f(β (ε − μ)) + density(G_k − G0_k) with G0_k(iω) = diag 1/(iω + μ − ε) (the bare bands by the
// Fermi function, the Σ part by TRIQS density() with tail fit, as density() does for the trace): max |N − N_ref| over k, σ.
double max_diff_to_bare_subtracted_density(charge_update_case const &c, double mu, nda::array<dcomplex, 4> const &N) {
  auto glatt_at_k  = triqs::modest::detail::lattice_gf_at_k(c.obe, mu, c.Sigma_dynamic, c.Sigma_static);
  auto const &mesh = c.Sigma_dynamic(0, 0).mesh();
  double diff      = 0;
  for (auto k_idx : range(c.obe.H.n_k()))
    for (auto sigma : range(N.extent(1))) {
      auto Hk = c.obe.H.H(sigma, k_idx);
      auto G  = glatt_at_k(k_idx, sigma);
      auto n_nu = c.obe.H.N_nu(sigma, k_idx);
      for (auto &&[n, iw] : enumerate(mesh))
        for (auto nu : range(n_nu)) G.data()(n, nu, nu) -= 1.0 / (dcomplex(iw) + mu - Hk(nu, nu));
      auto N_ref = density(G);
      for (auto nu : range(n_nu)) N_ref(nu, nu) += 1.0 / (1.0 + std::exp(mesh.beta() * (real(Hk(nu, nu)) - mu)));
      diff = std::max(diff, max_element(abs(N_ref - N(k_idx, sigma, r_all, r_all))));
    }
  return diff;
}

// Σ = 0: N_k = diag f(β (ε − μ)) for every band, also with all bands beyond the mesh cutoff (μ = −300 eV puts
// ε − μ ≈ 300 eV > ω_max ≈ 161 eV, where TRIQS density() of G_k gives ≈ −0.21 per band instead of 0).
TEST(charge_update, zero_sigma_fermi_function) { // NOLINT
  auto c = make_charge_update_case(false, false);
  for (double mu : {-0.04445945328245646, -300.0}) {
    auto N     = charge_density_correction(c.obe, mu, c.Sigma_dynamic, c.Sigma_static);
    double err = 0;
    for (auto k_idx : range(c.obe.H.n_k()))
      for (auto sigma : range(N.extent(1))) {
        auto Hk = c.obe.H.H(sigma, k_idx);
        for (auto nu : range(c.obe.H.N_nu(sigma, k_idx)))
          for (auto nup : range(c.obe.H.N_nu(sigma, k_idx))) {
            double f = (nu == nup) ? 1.0 / (1.0 + std::exp(40.0 * (real(Hk(nu, nu)) - mu))) : 0.0;
            err      = std::max(err, std::abs(N(k_idx, sigma, nu, nup) - f));
          }
      }
    EXPECT_LT(err, 1e-12) << "mu = " << mu;
  }
}

// Static Σ only (n_iw = 4096): the charge equals density() (same static split), N_k the bare-subtracted Matsubara
// reference up to its tail-fit error (9e-7, 1.5e-8, 2e-10 for n_iw = 1025, 4096, 16384); with the bands shifted beyond
// the mesh cutoff (μ = −300 eV) N_k = 0.
TEST(charge_update, static_sigma) { // NOLINT
  auto c         = make_charge_update_case(true, false, 4096);
  double mu      = -0.04445945328245646;
  auto N         = charge_density_correction(c.obe, mu, c.Sigma_dynamic, c.Sigma_static);
  double n_total = total_charge(c.obe, N);
  EXPECT_NEAR(n_total, density(c.obe, mu, c.Sigma_dynamic, c.Sigma_static), 1e-12);
  EXPECT_LT(max_diff_to_bare_subtracted_density(c, mu, N), 1e-7);
  auto N_empty = charge_density_correction(c.obe, -300.0, c.Sigma_dynamic, c.Sigma_static);
  EXPECT_LT(max_element(abs(N_empty)), 1e-12);
}

// Static + dynamic Σ (n_iw = 4096), all bands inside the mesh: N_k agrees with the bare-subtracted Matsubara reference,
// and its charge with density() (same static split and plain sum).
TEST(charge_update, dynamic_sigma) { // NOLINT
  auto c         = make_charge_update_case(true, true, 4096);
  double mu      = -0.04445945328245646;
  auto N         = charge_density_correction(c.obe, mu, c.Sigma_dynamic, c.Sigma_static);
  double n_total = total_charge(c.obe, N);
  EXPECT_NEAR(n_total, density(c.obe, mu, c.Sigma_dynamic, c.Sigma_static), 1e-12);
  EXPECT_LT(max_diff_to_bare_subtracted_density(c, mu, N), 1e-7);
}

// density() is Σ_k w Tr f(β(H∞ − μ)) with H∞ = H + P† Σ_static P (dense eigenvalues) for Σ = 0 and static Σ, also on a
// coarse mesh (n_iw = 64, ω_max ≈ 10 eV) and with every band beyond it (μ = ∓300 eV: all empty / all filled).
TEST(charge_update, density_static_exact) { // NOLINT
  for (bool with_static : {false, true}) {
    auto c = make_charge_update_case(with_static, false, 64);
    for (double mu : {-0.04445945328245646, -300.0, 300.0}) {
      double n_ref = dense_reference(c.obe, mu, c.Sigma_dynamic, c.Sigma_static, false).density;
      EXPECT_NEAR(density(c.obe, mu, c.Sigma_dynamic, c.Sigma_static), n_ref, 1e-10) << "with_static " << with_static << ", mu " << mu;
    }
  }
}

// Static + dynamic Σ: density() equals the dense reference Σ w [Tr f(H∞ − μ) + (1/β) Σ_n tr(G − G∞)] (G by inversion)
// on a coarse and a fine mesh.
TEST(charge_update, density_dynamic_dense_reference) { // NOLINT
  for (long n_iw : {64, 1025}) {
    auto c       = make_charge_update_case(true, true, n_iw);
    double mu    = -0.04445945328245646;
    double n_ref = dense_reference(c.obe, mu, c.Sigma_dynamic, c.Sigma_static, false).density;
    EXPECT_NEAR(density(c.obe, mu, c.Sigma_dynamic, c.Sigma_static), n_ref, 1e-11) << "n_iw " << n_iw;
  }
}

// Matrix-valued H in a rotated band basis (H' = V† H V, P' = P V): N' = V† N V for charge_density_correction, and the same
// density() (matrix-valued path), for static and static + dynamic Σ.
TEST(charge_update, rotated_basis) { // NOLINT
  for (bool with_dynamic : {false, true}) {
    auto c         = make_charge_update_case(true, with_dynamic, 256);
    double mu      = -0.04445945328245646;
    auto [obe_r, V] = rotated_bands(c.obe);
    auto N         = charge_density_correction(c.obe, mu, c.Sigma_dynamic, c.Sigma_static);
    auto N_r       = charge_density_correction(obe_r, mu, c.Sigma_dynamic, c.Sigma_static);
    double err     = 0;
    for (auto k : range(c.obe.H.n_k()))
      for (auto sigma : range(N.extent(1))) {
        auto R  = nda::range(c.obe.H.N_nu(sigma, k));
        auto Vk = nda::matrix<dcomplex>{V(k, R, R)};
        err     = std::max(err, max_element(abs(nda::matrix<dcomplex>{dagger(Vk) * nda::matrix<dcomplex>{N(k, sigma, R, R)} * Vk} - N_r(k, sigma, R, R))));
      }
    EXPECT_LT(err, 1e-12) << "with_dynamic " << with_dynamic;
    EXPECT_NEAR(density(obe_r, mu, c.Sigma_dynamic, c.Sigma_static), density(c.obe, mu, c.Sigma_dynamic, c.Sigma_static), 1e-12)
       << "with_dynamic " << with_dynamic;
  }
}

// Static Σ (Hartree-Fock): forces() = −∂Ω_HF/∂λ, Ω_HF = −(1/β) Σ w Σ_j ln(1 + e^{−β(e_j − μ)}) with P → P + λ δP, by central
// differences (h = 1e-4, error O(h²)), and equals the dense formula; on a coarse mesh (n_iw = 64), since nothing is summed.
TEST(charge_update, forces_static_sigma) { // NOLINT
  auto c = make_charge_update_case(true, false, 64);
  add_projector_derivatives(c.obe, 2);
  double mu = -0.04445945328245646, h = 1e-4;
  auto F    = forces(c.obe, mu, c.Sigma_dynamic, c.Sigma_static);
  auto ref  = dense_reference(c.obe, mu, c.Sigma_dynamic, c.Sigma_static);
  for (long d = 0; d < 2; ++d) {
    double omega_p = dense_reference(displaced(c.obe, d, h), mu, c.Sigma_dynamic, c.Sigma_static, false).omega_trunc;
    double omega_m = dense_reference(displaced(c.obe, d, -h), mu, c.Sigma_dynamic, c.Sigma_static, false).omega_trunc;
    std::cout << "static Σ, delta " << d << ": F " << F(d) << ", F − F_fd " << F(d) + (omega_p - omega_m) / (2 * h) << ", F − F_dense "
              << F(d) - ref.forces(d) << "\n";
    EXPECT_NEAR(F(d), -(omega_p - omega_m) / (2 * h), 1e-7) << "delta " << d;
    EXPECT_NEAR(F(d), ref.forces(d), 1e-12) << "delta " << d;
  }
}

// Static + dynamic Σ: forces() = −∂Ω_trunc/∂λ by central differences on the same mesh (Ω_trunc: static part exact, the
// rest summed over the mesh), equals the dense formula, and changes by < 1e-7 from n_iw = 1025 to 4096 (the remainder
// decays as 1/ω³ for δP P† + P δP† = 0).
TEST(charge_update, forces_dynamic_sigma) { // NOLINT
  double mu = -0.04445945328245646, h = 1e-4;
  auto c    = make_charge_update_case(true, true, 128);
  add_projector_derivatives(c.obe, 2);
  auto F   = forces(c.obe, mu, c.Sigma_dynamic, c.Sigma_static);
  auto ref = dense_reference(c.obe, mu, c.Sigma_dynamic, c.Sigma_static);
  for (long d = 0; d < 2; ++d) {
    double omega_p = dense_reference(displaced(c.obe, d, h), mu, c.Sigma_dynamic, c.Sigma_static, false).omega_trunc;
    double omega_m = dense_reference(displaced(c.obe, d, -h), mu, c.Sigma_dynamic, c.Sigma_static, false).omega_trunc;
    std::cout << "dynamic Σ, n_iw 128, delta " << d << ": F " << F(d) << ", F − F_fd " << F(d) + (omega_p - omega_m) / (2 * h)
              << ", F − F_dense " << F(d) - ref.forces(d) << "\n";
    EXPECT_NEAR(F(d), -(omega_p - omega_m) / (2 * h), 1e-7) << "delta " << d;
    EXPECT_NEAR(F(d), ref.forces(d), 1e-11) << "delta " << d;
  }
  auto c1 = make_charge_update_case(true, true, 1025);
  auto c4 = make_charge_update_case(true, true, 4096);
  add_projector_derivatives(c1.obe, 2);
  add_projector_derivatives(c4.obe, 2);
  auto F1 = forces(c1.obe, mu, c1.Sigma_dynamic, c1.Sigma_static);
  auto F4 = forces(c4.obe, mu, c4.Sigma_dynamic, c4.Sigma_static);
  for (long d = 0; d < 2; ++d) {
    std::cout << "dynamic Σ, delta " << d << ": F(n_iw 1025) − F(n_iw 4096) " << F1(d) - F4(d) << ", F(128) − F(4096) " << F(d) - F4(d) << "\n";
    EXPECT_NEAR(F1(d), F4(d), 1e-7) << "delta " << d;
  }
}

// dlr_imfreq mesh (β = 40, w_max = 100 eV covering the bands, ε = 1e-12): the same static + dynamic Σ gives the density
// and forces of the n_iw = 4096 imfreq mesh, where the plain sum is converged (forces change by 3.5e-9 from n_iw 1025).
TEST(charge_update, dlr_mesh) { // NOLINT
  double mu = -0.04445945328245646;
  auto c    = make_charge_update_case(true, true, 4096);
  auto c_dlr =
     make_charge_update_case_on(mesh::dlr_imfreq{40.0, statistic_enum::Fermion, 100.0, 1e-12}, true, true);
  add_projector_derivatives(c.obe, 2);
  add_projector_derivatives(c_dlr.obe, 2);
  double n     = density(c.obe, mu, c.Sigma_dynamic, c.Sigma_static);
  double n_dlr = density(c_dlr.obe, mu, c_dlr.Sigma_dynamic, c_dlr.Sigma_static);
  auto F       = forces(c.obe, mu, c.Sigma_dynamic, c.Sigma_static);
  auto F_dlr   = forces(c_dlr.obe, mu, c_dlr.Sigma_dynamic, c_dlr.Sigma_static);
  std::cout << "dlr: n − n_imfreq " << n_dlr - n << ", F − F_imfreq " << F_dlr(0) - F(0) << " " << F_dlr(1) - F(1) << "\n";
  EXPECT_NEAR(n_dlr, n, 1e-9);
  for (long d = 0; d < 2; ++d) EXPECT_NEAR(F_dlr(d), F(d), 1e-7) << "delta " << d;
}
