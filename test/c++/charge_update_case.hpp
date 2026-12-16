#pragma once
// Fixture and dense references shared by charge_update.cpp and static_split_mpi_test.cpp: the SrVO3 t2g bands with
// synthetic Σ and projector derivatives, and N_ν × N_ν evaluations of the density, the static/dynamic force split and
// the grand potential it differentiates, independent of the Woodbury paths of the library.
#include "./common.hpp"
#include "triqs_modest/chargedensity.hpp"
#include "triqs_modest/forces.hpp"

// SrVO3 t2g fixture (bands within −7.3 … 9.9 eV), β = 40: the mesh of n_iw frequencies reaches ω_max = π (2 n_iw) / β
// (≈ 161 eV for n_iw = 1025).
template <typename Mesh> struct charge_update_case_on {
  one_body_elements_on_grid obe;
  block2_gf<Mesh, matrix_valued> Sigma_dynamic;
  nda::array<nda::matrix<dcomplex>, 2> Sigma_static;
};
using charge_update_case = charge_update_case_on<imfreq>;

// Embedded Σ of the SrVO3 t2g fixture.  with_static: Σ_static(α, σ) = (0.4 ± 0.2) I + Hermitian off-diagonal part;
// with_dynamic: Σ_dynamic(α, σ)(iω)_mm = a_m / (iω − b_m) with a_m = 0.3 + 0.1 m, b_m = 0.5 (−1)^(m+σ).
// The mesh is an imfreq (make_charge_update_case) or a dlr_imfreq mesh.
template <typename Mesh> charge_update_case_on<Mesh> make_charge_update_case_on(Mesh const &mesh, bool with_static, bool with_dynamic) {
  auto [target_density, obe] = one_body_elements_from_dft_converter("ref_data/SrVO3-cubic-t2g.ref.h5");
  auto E                     = make_embedding(obe.C_space);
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

charge_update_case make_charge_update_case(bool with_static, bool with_dynamic, long n_iw = 1025) {
  return make_charge_update_case_on(mesh::imfreq{40.0, statistic_enum::Fermion, n_iw}, with_static, with_dynamic);
}

// Σ_k w_k Σ_σ Tr N_k(σ)
double total_charge(one_body_elements_on_grid const &obe, nda::array<dcomplex, 4> const &N) {
  double n_total = 0;
  for (auto k_idx : range(obe.H.n_k()))
    for (auto sigma : range(N.extent(1))) n_total += obe.H.k_weights(k_idx) * real(nda::trace(nda::matrix<dcomplex>{N(k_idx, sigma, r_all, r_all)}));
  return n_total;
}


inline double fermi_function(double beta, double x) { return 0.5 * (1.0 - std::tanh(0.5 * beta * x)); }

// Projector derivatives δP_k = A_k P_k + X_k (1 − P_k† P_k) with A_k anti-Hermitian, so that δP P† + P δP† = 0 where
// P P† = 1 (to 3e-8 in this fixture), as for the orthonormal projectors of a DFT code.
inline void add_projector_derivatives(one_body_elements_on_grid &obe, long n_delta) {
  auto const &P_k = obe.P.P_k;
  long n_k = P_k.extent(0), n_sd = P_k.extent(1), M = P_k.extent(2);
  auto dP = nda::array<dcomplex, 5>(nda::zeros<dcomplex>(n_k, n_sd, n_delta, M, P_k.extent(3)));
  for (long k = 0; k < n_k; ++k)
    for (long s = 0; s < n_sd; ++s)
      for (long d = 0; d < n_delta; ++d) {
        long n_nu = obe.P.n_bands_per_k(k, s);
        auto R    = nda::range(n_nu);
        auto P    = nda::matrix<dcomplex>{P_k(k, s, r_all, R)};
        auto A    = nda::matrix<dcomplex>(M, M);
        auto X    = nda::matrix<dcomplex>(M, n_nu);
        for (long a = 0; a < M; ++a)
          for (long b = 0; b < M; ++b) A(a, b) = dcomplex{0.3 * std::sin(1.0 + k + 2 * d + 3 * a + 5 * b), 0.2 * std::cos(2.0 + k + d + a + 2 * b)};
        A = A - dagger(A);
        for (long a = 0; a < M; ++a)
          for (long nu = 0; nu < n_nu; ++nu) X(a, nu) = dcomplex{0.1 * std::cos(0.5 + k + 3 * d + 2 * a + 0.7 * nu), 0.1 * std::sin(1.5 + 2 * k + d + a + 0.3 * nu)};
        dP(k, s, d, r_all, R) = A * P + X * (nda::eye<dcomplex>(n_nu) - dagger(P) * P);
      }
  obe.P.delta_P_k = dP;
}

// The same obe with P → P + λ δP_δ.
inline one_body_elements_on_grid displaced(one_body_elements_on_grid obe, long delta, double lambda) {
  auto const &dP = obe.P.delta_P_k.value();
  for (long k = 0; k < dP.extent(0); ++k)
    for (long s = 0; s < dP.extent(1); ++s) obe.P.P_k(k, s, r_all, r_all) += lambda * dP(k, s, delta, r_all, r_all);
  return obe;
}

// H'_k = V_k† H_k V_k, P'_k = P_k V_k, δP'_k = δP_k V_k with a k-dependent unitary V_k (eigenvectors of a Hermitian
// matrix): a matrix-valued H with G'_k = V_k† G_k V_k. Returns the rotated obe and V (n_k, N_ν, N_ν).
inline std::pair<one_body_elements_on_grid, nda::array<dcomplex, 3>> rotated_bands(one_body_elements_on_grid obe) {
  long n_k = obe.H.n_k(), n_sd = obe.H.H_k.extent(1), n_nu_max = obe.H.H_k.extent(2);
  auto V   = nda::array<dcomplex, 3>(nda::zeros<dcomplex>(n_k, n_nu_max, n_nu_max));
  for (long k = 0; k < n_k; ++k) {
    long n_nu = obe.H.n_bands_per_k(k, 0);
    auto R    = nda::range(n_nu);
    auto B    = nda::matrix<dcomplex>(n_nu, n_nu);
    for (long a = 0; a < n_nu; ++a)
      for (long b = 0; b < n_nu; ++b) B(a, b) = dcomplex{std::sin(1.0 + k + a + 2 * b), std::cos(0.3 * k + 2 * a + b)};
    auto Vk         = nda::matrix<dcomplex>{std::get<1>(nda::linalg::eigh(nda::matrix<dcomplex>{B + dagger(B)}))};
    V(k, R, R)      = Vk;
    for (long s = 0; s < n_sd; ++s) {
      obe.H.H_k(k, s, R, R)          = dagger(Vk) * nda::matrix<dcomplex>{obe.H.H_k(k, s, R, R)} * Vk;
      obe.P.P_k(k, s, r_all, R)      = nda::matrix<dcomplex>{obe.P.P_k(k, s, r_all, R)} * Vk;
      if (obe.P.delta_P_k.has_value())
        for (long d = 0; d < obe.P.delta_P_k->extent(2); ++d)
          (*obe.P.delta_P_k)(k, s, d, r_all, R) = nda::matrix<dcomplex>{(*obe.P.delta_P_k)(k, s, d, r_all, R)} * Vk;
    }
  }
  obe.H.matrix_valued = true;
  return {std::move(obe), std::move(V)};
}

// Dense N_ν × N_ν quantities at one (k, σ): P† X P for embedded blocks X(α) (Σ_static, or Σ_dynamic at one frequency).
inline nda::matrix<dcomplex> dense_upfold(one_body_elements_on_grid const &obe, std::vector<long> const &decomp, long k, long sigma,
                                          auto const &block_of_alpha) {
  auto P   = obe.P.P(sigma, k);
  long n   = obe.H.N_nu(sigma, k);
  auto out = nda::matrix<dcomplex>(nda::zeros<dcomplex>(n, n));
  long off = 0;
  for (long alpha = 0; alpha < long(decomp.size()); ++alpha) {
    auto X  = nda::matrix<dcomplex>{block_of_alpha(alpha)};
    auto Pa = nda::matrix<dcomplex>{P(nda::range(off, off + X.extent(0)), r_all)};
    out += dagger(Pa) * X * Pa;
    off += X.extent(0);
  }
  return out;
}

// Dense δP† X P + P† X δP at one (k, σ, δ).
inline nda::matrix<dcomplex> dense_upfold_derivative(one_body_elements_on_grid const &obe, std::vector<long> const &decomp, long k, long sigma, long delta,
                                                     auto const &block_of_alpha) {
  auto P   = obe.P.P(sigma, k);
  auto dP  = obe.P.delta_P(sigma, k).value();
  long n   = obe.H.N_nu(sigma, k);
  auto out = nda::matrix<dcomplex>(nda::zeros<dcomplex>(n, n));
  long off = 0;
  for (long alpha = 0; alpha < long(decomp.size()); ++alpha) {
    auto X   = nda::matrix<dcomplex>{block_of_alpha(alpha)};
    auto R   = nda::range(off, off + X.extent(0));
    auto Pa  = nda::matrix<dcomplex>{P(R, r_all)};
    auto dPa = nda::matrix<dcomplex>{dP(delta, R, r_all)};
    out += dagger(dPa) * X * Pa + dagger(Pa) * X * dPa;
    off += X.extent(0);
  }
  return out;
}

// Dense references with H∞ = H + P† Σ_static P = U diag(e) U† (full H_k), G = (iω + μ − H − P† Σ(iω) P)⁻¹ by inversion,
// and plain sums over the mesh:
//   density = Σ w [Σ_j f(e_j − μ) + (1/β) Σ_n (tr G − Σ_j 1/(iω_n + μ − e_j))]
//   forces_δ = −Σ w [Σ_j f(e_j − μ) v_δj + (1/β) Σ_n (tr(G V_δ) − Σ_j v_δj/(iω_n + μ − e_j))],  v_δj = (U† V∞_δ U)_jj
//   Ω_trunc  = Σ w [−(1/β) Σ_j ln(1 + e^{−β(e_j − μ)}) − (1/β) Σ_n ln|det(1 − G∞ P† Σ_dynamic P)|]
// (Ω_trunc: −(1/β) Σ_n Tr ln(−G⁻¹) with the static part summed exactly and the rest over the mesh; forces = −∂Ω_trunc/∂λ.)
struct dense_reference_t {
  double density;
  nda::vector<double> forces;
  double omega_trunc;
};

inline dense_reference_t dense_reference(one_body_elements_on_grid const &obe, double mu, block2_gf<imfreq, matrix_valued> const &Sigma_dynamic,
                                         nda::array<nda::matrix<dcomplex>, 2> const &Sigma_static, bool with_forces = true) {
  auto const &mesh = Sigma_dynamic(0, 0).mesh();
  double beta      = mesh.beta();
  long n_delta     = (with_forces and obe.P.delta_P_k.has_value()) ? obe.P.delta_P_k->extent(2) : 0;
  auto decomp      = get_struct(Sigma_dynamic).dims(r_all, 0) | tl::to<std::vector>();
  dense_reference_t ref{0.0, nda::vector<double>(nda::zeros<double>(n_delta)), 0.0};
  for (long k = 0; k < obe.H.n_k(); ++k)
    for (long sigma = 0; sigma < Sigma_dynamic.size2(); ++sigma) {
      double w    = obe.H.k_weights(k);
      long n      = obe.H.N_nu(sigma, k);
      auto H      = nda::matrix<dcomplex>{obe.H.H(sigma, k)};
      auto Hinf   = nda::matrix<dcomplex>{H + dense_upfold(obe, decomp, k, sigma, [&](long a) { return Sigma_static(a, sigma); })};
      auto [e, U] = nda::linalg::eigh(Hinf);
      auto v      = nda::matrix<dcomplex>(nda::zeros<dcomplex>(n_delta, n));
      auto V_inf  = std::vector<nda::matrix<dcomplex>>{};
      for (long d = 0; d < n_delta; ++d) {
        V_inf.push_back(dense_upfold_derivative(obe, decomp, k, sigma, d, [&](long a) { return Sigma_static(a, sigma); }));
        auto UVU = nda::matrix<dcomplex>{dagger(U) * V_inf[d] * U};
        for (long j = 0; j < n; ++j) v(d, j) = UVU(j, j);
      }
      for (long j = 0; j < n; ++j) {
        ref.density += w * fermi_function(beta, e(j) - mu);
        ref.omega_trunc += w * (-std::log1p(std::exp(-std::abs(beta * (e(j) - mu)))) / beta - std::max(0.0, -(e(j) - mu)));
        for (long d = 0; d < n_delta; ++d) ref.forces(d) -= w * real(fermi_function(beta, e(j) - mu) * v(d, j));
      }
      for (auto &&[i_w, iw] : enumerate(mesh)) {
        auto z     = dcomplex(iw) + mu;
        auto S_dyn = [&](long a) { return nda::matrix<dcomplex>{Sigma_dynamic(a, sigma).data()(i_w, r_all, r_all)}; };
        auto U_dyn = dense_upfold(obe, decomp, k, sigma, S_dyn);
        auto G_inf = nda::linalg::inv(nda::matrix<dcomplex>{z * nda::eye<dcomplex>(n) - Hinf});
        auto G     = nda::linalg::inv(nda::matrix<dcomplex>{z * nda::eye<dcomplex>(n) - Hinf - U_dyn});
        dcomplex tr_G_inf = 0;
        for (long j = 0; j < n; ++j) tr_G_inf += 1.0 / (z - e(j));
        ref.density += w * real(nda::trace(G) - tr_G_inf) / beta;
        ref.omega_trunc -= w * std::log(std::abs(nda::linalg::det(nda::matrix<dcomplex>{nda::eye<dcomplex>(n) - G_inf * U_dyn}))) / beta;
        for (long d = 0; d < n_delta; ++d) {
          auto V = nda::matrix<dcomplex>{V_inf[d] + dense_upfold_derivative(obe, decomp, k, sigma, d, S_dyn)};
          dcomplex tr_G_inf_V = 0;
          for (long j = 0; j < n; ++j) tr_G_inf_V += v(d, j) / (z - e(j));
          ref.forces(d) -= w * real(nda::trace(nda::matrix<dcomplex>{G * V}) - tr_G_inf_V) / beta;
        }
      }
    }
  return ref;
}
