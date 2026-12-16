#include "./common.hpp"
#include "triqs_modest/chargedensity.hpp"

// SrVO3 t2g fixture (bands within −7.3 … 9.9 eV), β = 40: the mesh of n_iw frequencies reaches ω_max = π (2 n_iw) / β
// (≈ 161 eV for n_iw = 1025).
struct charge_update_case {
  one_body_elements_on_grid obe;
  block2_gf<imfreq, matrix_valued> Sigma_dynamic;
  nda::array<nda::matrix<dcomplex>, 2> Sigma_static;
};

// Embedded Σ of the SrVO3 t2g fixture.  with_static: Σ_static(α, σ) = (0.4 ± 0.2) I + Hermitian off-diagonal part;
// with_dynamic: Σ_dynamic(α, σ)(iω)_mm = a_m / (iω − b_m) with a_m = 0.3 + 0.1 m, b_m = 0.5 (−1)^(m+σ).
charge_update_case make_charge_update_case(bool with_static, bool with_dynamic, long n_iw = 1025) {
  auto [target_density, obe] = one_body_elements_from_dft_converter("ref_data/SrVO3-cubic-t2g.ref.h5");
  auto E                     = make_embedding(obe.C_space);
  auto const mesh            = mesh::imfreq{40.0, statistic_enum::Fermion, n_iw};
  auto Sigma_imps            = E.make_zero_imp_self_energies(mesh);
  auto Sigma_imp_dynamic     = Sigma_imps | stdv::transform([](auto &x) { return x.first; }) | tl::to<std::vector>();
  auto Sigma_imp_static      = Sigma_imps | stdv::transform([](auto &x) { return x.second; }) | tl::to<std::vector>();
  auto [Sigma_dynamic, Sigma_static] = E.embed(Sigma_imp_dynamic, Sigma_imp_static);

  for (auto alpha : range(Sigma_dynamic.size1())) {
    for (auto sigma : range(Sigma_dynamic.size2())) {
      auto &S_stat = Sigma_static(alpha, sigma);
      long m_dim   = S_stat.extent(0);
      if (with_static) {
        for (auto m : range(m_dim)) {
          S_stat(m, m) = 0.4 + (sigma == 0 ? 0.2 : -0.2);
          for (auto mp : range(m + 1, m_dim)) {
            S_stat(m, mp) = dcomplex{0.05 * (m + 1), 0.03 * (mp - m)};
            S_stat(mp, m) = std::conj(S_stat(m, mp));
          }
        }
      }
      if (with_dynamic) {
        for (auto &&[n, iw] : enumerate(mesh))
          for (auto m : range(m_dim)) Sigma_dynamic(alpha, sigma).data()(n, m, m) = (0.3 + 0.1 * m) / (dcomplex(iw) - 0.5 * ((m + sigma) % 2 == 0 ? 1 : -1));
      }
    }
  }
  return {std::move(obe), std::move(Sigma_dynamic), std::move(Sigma_static)};
}

// Σ_k w_k Σ_σ Tr N_k(σ)
double total_charge(one_body_elements_on_grid const &obe, nda::array<dcomplex, 4> const &N) {
  double n_total = 0;
  for (auto k_idx : range(obe.H.n_k()))
    for (auto sigma : range(N.extent(1))) n_total += obe.H.k_weights(k_idx) * real(nda::trace(nda::matrix<dcomplex>{N(k_idx, sigma, r_all, r_all)}));
  return n_total;
}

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
// ε − μ ≈ 300 eV > ω_max ≈ 161 eV, where a Matsubara sum of G_k gives ≈ −0.08 per band instead of 0).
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

// Static Σ only (n_iw = 4096): the charge equals density() and N_k the bare-subtracted Matsubara reference, both
// up to their tail-fit error (charge: 9e-7, 1.5e-8, 2e-10 for n_iw = 1025, 4096, 16384); with the bands shifted beyond
// the mesh cutoff (μ = −300 eV) N_k = 0.
TEST(charge_update, static_sigma) { // NOLINT
  auto c         = make_charge_update_case(true, false, 4096);
  double mu      = -0.04445945328245646;
  auto N         = charge_density_correction(c.obe, mu, c.Sigma_dynamic, c.Sigma_static);
  double n_total = total_charge(c.obe, N);
  EXPECT_NEAR(n_total, density(c.obe, mu, c.Sigma_dynamic, c.Sigma_static), 5e-8);
  EXPECT_LT(max_diff_to_bare_subtracted_density(c, mu, N), 1e-7);
  auto N_empty = charge_density_correction(c.obe, -300.0, c.Sigma_dynamic, c.Sigma_static);
  EXPECT_LT(max_element(abs(N_empty)), 1e-12);
}

// Static + dynamic Σ (n_iw = 4096), all bands inside the mesh: N_k agrees with the bare-subtracted Matsubara reference,
// and its charge with density().
TEST(charge_update, dynamic_sigma) { // NOLINT
  auto c         = make_charge_update_case(true, true, 4096);
  double mu      = -0.04445945328245646;
  auto N         = charge_density_correction(c.obe, mu, c.Sigma_dynamic, c.Sigma_static);
  double n_total = total_charge(c.obe, N);
  EXPECT_NEAR(n_total, density(c.obe, mu, c.Sigma_dynamic, c.Sigma_static), 5e-8);
  EXPECT_LT(max_diff_to_bare_subtracted_density(c, mu, N), 1e-7);
}
