#pragma once
#include "utils/defs.hpp"
#include "utils/gf_supp.hpp"
#include <triqs/mesh.hpp>
#include "downfolding.hpp"
#include "./lattice_gf_helpers.hpp"

namespace triqs::modest {

  namespace detail {

    /**
     * @brief Static band-basis Hamiltonian \f$ H^\infty_k = H_k + P_k^\dagger \Sigma_\mathrm{static} P_k \f$ at one (k, σ).
     *
     * Called by charge_density_correction for its analytic Fermi-function part. Σ_static is upfolded block by block
     * with the embedding decomposition `decomp` (the first dims of get_struct(Σ)), as upfold_self_energy_at_freq does;
     * that helper always adds Σ_dynamic at one frequency, so it cannot give the static part alone. With
     * `diagonal_H`, only the diagonal of H_k is used, matching the Woodbury path where M₀ = ω + μ − ε_ν(k).
     */
    inline nda::matrix<dcomplex> static_band_hamiltonian(one_body_elements_on_grid const &obe, nda::array<nda::matrix<dcomplex>, 2> const &Sigma_static,
                                                         std::vector<long> const &decomp, long k_idx, long sigma, bool diagonal_H) {
      auto N_nu_k = obe.H.N_nu(sigma, k_idx);
      auto Hk     = obe.H.H(sigma, k_idx);
      auto H_inf  = nda::matrix<dcomplex>{nda::zeros<dcomplex>(N_nu_k, N_nu_k)};
      if (diagonal_H) {
        for (auto nu : range(N_nu_k)) H_inf(nu, nu) = Hk(nu, nu);
      } else {
        H_inf = Hk;
      }
      for (auto &&[alpha, R] : enumerated_sub_slices(decomp)) {
        auto P = obe.P.P(sigma, k_idx)(R, r_all);
        H_inf += dagger(P) * Sigma_static(alpha, sigma) * P;
      }
      return H_inf;
    }

  } // namespace detail

  /**
 * @brief Compute the charge density correction from DMFT
 *
 * Compute the charge density correction in the band basis \f$ N_{\nu\nu'}(\mathbf{k}) = \langle c^\dagger_{\nu'} c_\nu \rangle \f$
 * from the lattice Green's function \f$ G_k(i\omega_n) = [i\omega_n + \mu - H_k - P_k^\dagger (\Sigma_\mathrm{dynamic}(i\omega_n)
 * + \Sigma_\mathrm{static}) P_k]^{-1} \f$.
 *
 * The static part is treated analytically: with \f$ H^\infty_k = H_k + P_k^\dagger \Sigma_\mathrm{static} P_k = U \mathrm{diag}(e) U^\dagger \f$,
 * \f[
 *   N_k = U f(e - \mu) U^\dagger + \frac{1}{\beta} \sum_n \big[ G_k(i\omega_n) - U (i\omega_n + \mu - e)^{-1} U^\dagger \big],
 * \f]
 * where the sum runs over the full ±n mesh without tail fit (the summand decays as \f$ 1/\omega^3 \f$ for a dynamic part
 * that decays as \f$ 1/\omega \f$). A Matsubara sum of the full \f$ G_k \f$ is wrong for bands with \f$ |\varepsilon - \mu| \f$
 * beyond the mesh cutoff (≈ −0.08 instead of 0 for an empty band above it); the Fermi function has no cutoff.
 * For \f$ \Sigma_\mathrm{dynamic} \equiv 0 \f$ the sum vanishes and is skipped.
 *
 * @tparam Mesh The mesh type (the full imfreq mesh)
 * @param obe The one-body elements on the grid
 * @param mu The chemical potential
 * @param Sigma_dynamic The dynamic part of the self-energy
 * @param Sigma_static The static part of the self-energy
 * @return The charge density correction in the band basis \f$ N_{\nu\nu'}(\mathbf{k}) \f$, indexed (k, σ, ν, ν')
 */
  template <typename Mesh>
  nda::array<dcomplex, 4> charge_density_correction(one_body_elements_on_grid const &obe, double mu,
                                                    block2_gf<Mesh, matrix_valued> const &Sigma_dynamic,
                                                    nda::array<nda::matrix<dcomplex>, 2> const &Sigma_static) {
    static_assert(std::is_same_v<Mesh, imfreq>, "charge_density_correction sums over a full Matsubara mesh");

    auto n_sigma = obe.C_space.n_sigma();
    auto n_k     = obe.H.n_k();

    // Output: band-basis density matrix per (k, σ).  Use n_nu = max over k of N_ν(0, k).
    auto n_nu_k     = range(n_k) | stdv::transform([&obe](auto k_idx) { return obe.H.N_nu(0, k_idx); }) | tl::to<std::vector>();
    auto n_nu       = *std::max_element(begin(n_nu_k), end(n_nu_k));
    auto N_nu_nup_k = nda::zeros<dcomplex>(n_k, n_sigma, n_nu, n_nu);

    auto const &mesh = Sigma_dynamic(0, 0).mesh();
    if (mesh.positive_only()) throw std::runtime_error("charge_density_correction: needs the full Matsubara mesh (positive and negative n)");
    double beta  = mesh.beta();
    auto Fermi   = [](double x) { return (x > 0 ? exp(-x) / (1 + exp(-x)) : 1 / (1 + exp(x))); };
    auto omegas  = mesh | tl::to<std::vector<dcomplex>>();
    auto decomp  = get_struct(Sigma_dynamic).dims(r_all, 0) | tl::to<std::vector>();
    bool dynamic = detail::detect_active_subspace(Sigma_dynamic, decomp).rank > 0;

    // Σ_total and its active subspace for the Woodbury path (diagonal H only).
    auto Sigma_total  = detail::make_sigma_total(Sigma_dynamic, Sigma_static);
    auto active       = detail::detect_active_subspace(Sigma_total, decomp);
    auto Sa_per_sigma = range(n_sigma) | stdv::transform([&](long sigma) { return detail::compute_sigma_active(Sigma_total, active, sigma); })
       | tl::to<std::vector>();
    auto glatt_at_k = detail::lattice_gf_at_k(obe, mu, Sigma_dynamic, Sigma_static);

    // Each rank fills the (k, σ) slots of its k-chunk; the other slots stay zero until the all_reduce.
    mpi::communicator comm = {};

#pragma omp parallel for collapse(2) default(none)                                                                                                   \
   shared(comm, n_k, n_sigma, beta, Fermi, omegas, decomp, dynamic, obe, mu, Sigma_static, active, Sa_per_sigma, glatt_at_k, N_nu_nup_k, r_all)
    for (auto k_idx : mpi::chunk(range(n_k), comm)) {
      for (auto sigma : range(n_sigma)) {
        auto N_nu_k = obe.H.N_nu(sigma, k_idx);

        // 1. H∞ = H_k + P_k† Σ_static P_k
        // 2. H∞ = U diag(e) U†
        auto H_inf  = detail::static_band_hamiltonian(obe, Sigma_static, decomp, k_idx, sigma, !obe.H.matrix_valued);
        auto [e, U] = nda::linalg::eigh(H_inf);

        // 3. N∞ = U diag(f(e − μ)) U†
        auto Uf = nda::matrix<dcomplex>{U};
        for (auto j : range(N_nu_k))
          for (auto nu : range(N_nu_k)) Uf(nu, j) *= Fermi(beta * (e(j) - mu));
        auto N_k = nda::matrix<dcomplex>{Uf * dagger(U)};

        if (dynamic) {
          // 4. S_G = Σ_n G_k(iω_n),  s∞_j = Σ_n 1/(iω_n + μ − e_j)
          auto S_G = nda::zeros<dcomplex>(N_nu_k, N_nu_k);
          if (obe.H.matrix_valued) {
            auto Glatt = glatt_at_k(k_idx, sigma);
            for (long n = 0; n < long(omegas.size()); ++n) S_G += Glatt.data()(n, r_all, r_all);
          } else {
            // G_k(ν, ν') = D(ν) δ_νν' + D(ν) · (Q† · K · Q)(ν, ν') · D(ν'),  D(n, ν) = 1/(ω_n + μ − ε_ν(k)),
            // Q = obe.P[active, :]   (rank × N_ν_k),  K = Σ_a (I − G0_QQ Σ_a)⁻¹ (rank-reduced Woodbury).
            auto Hk     = obe.H.H(sigma, k_idx);
            auto P_full = obe.P.P(sigma, k_idx);
            auto Q      = nda::matrix<dcomplex>(active.rank, N_nu_k);
            for (auto c : range(active.rank))
              for (auto nu : range(N_nu_k)) Q(c, nu) = P_full(active.c_indices[c], nu);
            auto bare        = detail::compute_bare_projected(obe, obe.P, mu, k_idx, sigma, omegas, active);
            auto const &Sa_n = Sa_per_sigma[sigma];
            auto D           = nda::vector<dcomplex>(N_nu_k);
            for (long n = 0; n < long(omegas.size()); ++n) {
              for (auto nu : range(N_nu_k)) D(nu) = 1.0 / (omegas[n] + mu - Hk(nu, nu));
              auto Sa       = nda::matrix<dcomplex>{Sa_n(n, r_all, r_all)};
              auto Yaa      = nda::matrix<dcomplex>{bare.G0_QQ(n, r_all, r_all)};
              auto KQ       = detail::apply_K(Sa, Yaa, Q);
              auto Q_dag_KQ = nda::matrix<dcomplex>{dagger(Q) * KQ};
              for (auto nu : range(N_nu_k))
                for (auto nup : range(N_nu_k)) S_G(nu, nup) += D(nu) * Q_dag_KQ(nu, nup) * D(nup);
              for (auto nu : range(N_nu_k)) S_G(nu, nu) += D(nu);
            }
          }
          auto Us = nda::matrix<dcomplex>{U};
          for (auto j : range(N_nu_k)) {
            dcomplex s_inf_j = 0;
            for (long n = 0; n < long(omegas.size()); ++n) s_inf_j += 1.0 / (omegas[n] + mu - e(j));
            for (auto nu : range(N_nu_k)) Us(nu, j) *= s_inf_j;
          }
          // 5. N_k = N∞ + (1/β) [S_G − U diag(s∞) U†]
          N_k += (S_G - Us * dagger(U)) / beta;
        }

        auto r_window                                = nda::range(0, N_nu_k);
        N_nu_nup_k(k_idx, sigma, r_window, r_window) = N_k;
      }
    }

    N_nu_nup_k = mpi::all_reduce(N_nu_nup_k, comm);
    return N_nu_nup_k;
  }

  template nda::array<dcomplex, 4> charge_density_correction(one_body_elements_on_grid const &obe, double mu,
                                                             block2_gf<imfreq, matrix_valued> const &Sigma_dynamic,
                                                             nda::array<nda::matrix<dcomplex>, 2> const &Sigma_static);

} // namespace triqs::modest
