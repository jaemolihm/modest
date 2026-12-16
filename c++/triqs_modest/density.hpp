// Copyright (c) 2025--present, The Simons Foundation
// This file is part of TRIQS/modest and is licensed under the terms of GPLv3 or later.
// SPDX-License-Identifier: GPL-3.0-or-later
// See LICENSE in the root of this distribution for details.

#pragma once
#include <nda/nda.hpp>
#include <triqs/gfs.hpp>
#include <itertools/omp_chunk.hpp>
#include <triqs/lattice/brillouin_zone.hpp>
#include "./downfolding.hpp"
#include "./lattice_gf_helpers.hpp"
#include <triqs/experimental/utility/root_finder.hpp>

namespace triqs::modest {

#pragma omp declare reduction(gf_sum : gf<imfreq, scalar_valued> : omp_out += omp_in) initializer(omp_priv = gf{omp_orig.mesh()})
#pragma omp declare reduction(gf_sum : gf<dlr_imfreq, scalar_valued> : omp_out += omp_in) initializer(omp_priv = gf{omp_orig.mesh()})

  //-------------------------------------------------------------------------------------------
  /**
   * @ingroup mu
   * @brief Compute the density of the lattice Green's function with a self-energy.
   *
   * @details With the static band Hamiltonian \f$ H^\infty_k = H_k + P_k^\dagger \Sigma_\mathrm{static} P_k \f$
   * (eigenvalues \f$ e_{kj} \f$) and \f$ G^\infty_k(i\omega_n) = (i\omega_n + \mu - H^\infty_k)^{-1} \f$,
   * \f[
   *   n = \sum_{k\sigma} w_k \Big[ \sum_j f(\beta(e_{kj} - \mu))
   *       + \frac{1}{\beta} \sum_n \mathrm{tr}\big( G_k(i\omega_n) - G^\infty_k(i\omega_n) \big) \Big],
   * \f]
   * the trace of charge_density_correction. The Fermi part is exact for every band (a Matsubara sum of \f$ G_k \f$ is
   * wrong for bands beyond the mesh cutoff); the remainder decays as \f$ 1/\omega^3 \f$, is summed without tail fit
   * (detail::matsubara_sum_of_remainder) and vanishes for \f$ \Sigma_\mathrm{dynamic} \equiv 0 \f$, where it is skipped.
   * For a diagonal \f$ H_k \f$, \f$ \mathrm{tr}(G_k - G^0_k) \f$ with \f$ G^0_k = (i\omega_n + \mu - \varepsilon_k)^{-1} \f$
   * is the rank-reduced Woodbury trace \f$ \mathrm{tr}(K\, Q M_0^{-2} Q^\dagger) \f$ of Σ_total, and
   * \f$ \mathrm{tr}(G^0_k - G^\infty_k) = \sum_\nu (i\omega_n + \mu - \varepsilon_{k\nu})^{-1} - \sum_j (i\omega_n + \mu - e_{kj})^{-1} \f$.
   *
   * @tparam Mesh The mesh type (full imfreq mesh, or dlr_imfreq).
   * @param obe One-body elements.
   * @param mu Chemical potential.
   * @param Sigma_dynamic Dynamic part of the embedded self-energy.
   * @param Sigma_static Static part of the embedded self-energy.
   * @return Electron density of the lattice Green's function.
   */
  template <typename Mesh>
  double density(one_body_elements_on_grid const &obe, double mu,
                 // add magnetic field,
                 block2_gf<Mesh, matrix_valued> const &Sigma_dynamic, nda::array<nda::matrix<dcomplex>, 2> const &Sigma_static) {

    if (obe.H.matrix_valued) return density_for_matrix_valued_impl(obe, mu, Sigma_dynamic, Sigma_static);

    auto const &mesh   = Sigma_dynamic(0, 0).mesh();
    double beta        = mesh.beta();
    auto n_sigma       = Sigma_dynamic.size2();
    auto n_k           = obe.H.n_k();
    auto remainder     = gf{mesh};                       // Σ_{k,σ} w_k tr(G_k − G∞_k)(iω_n)
    auto fermi_k       = nda::zeros<double>(n_k, n_sigma); // w_k Σ_j f(β(e_kj − μ)), summed in (k, σ) order below

    // OP : we don't have a Fermi function in TRIQS ??
    auto Fermi = [](double x) { return (x > 0 ? exp(-x) / (1 + exp(-x)) : 1 / (1 + exp(x))); };

    auto omegas  = mesh | tl::to<std::vector<dcomplex>>();
    auto decomp  = get_struct(Sigma_dynamic).dims(r_all, 0) | tl::to<std::vector>();
    bool dynamic = detail::detect_active_subspace(Sigma_dynamic, decomp).rank > 0;

    // Σ_total = Σ_dynamic + Σ_static and its active subspace, for the Woodbury trace of G_k (dynamic case only).
    auto Sigma_total  = detail::make_sigma_total(Sigma_dynamic, Sigma_static);
    auto active       = detail::detect_active_subspace(Sigma_total, decomp);
    auto Sa_per_sigma = std::vector<nda::array<dcomplex, 3>>{};
    if (dynamic)
      for (auto sigma : range(n_sigma)) Sa_per_sigma.push_back(detail::compute_sigma_active(Sigma_total, active, sigma));

    mpi::communicator comm = {};
#pragma omp parallel for collapse(2) reduction(gf_sum : remainder) default(none)                                                                    \
   shared(comm, r_all, n_k, n_sigma, obe, mu, beta, Fermi, omegas, decomp, dynamic, Sigma_static, active, Sa_per_sigma, fermi_k)
    for (auto k_idx : mpi::chunk(range(n_k), comm)) {
      for (auto sigma : range(n_sigma)) {
        auto w_k = obe.H.k_weights(k_idx);

        // 1. H∞ = diag(ε_k) + P_k† Σ_static P_k,  e = eig(H∞)
        // 2. Tr f(β(H∞ − μ)) = Σ_j f(β(e_j − μ))
        auto e           = nda::linalg::eigvalsh(detail::static_band_hamiltonian(obe, Sigma_static, decomp, k_idx, sigma, true));
        double fermi_acc = 0;
        for (auto j : range(e.size())) fermi_acc += Fermi(beta * (e(j) - mu));
        fermi_k(k_idx, sigma) = w_k * fermi_acc;

        if (!dynamic) continue;

        // 3. tr(G − G∞)(iω_n) = tr(K · Q M₀⁻² Q†) + Σ_ν 1/(iω_n + μ − ε_ν) − Σ_j 1/(iω_n + μ − e_j),
        //    K = Σ_a (I − G0_QQ Σ_a)⁻¹ with Σ_a = Σ_total on the active rows (apply_K).
        auto bare        = detail::compute_bare_projected(obe, obe.P, mu, k_idx, sigma, omegas, active);
        auto const &Sa_n = Sa_per_sigma[sigma];
        for (long n = 0; n < long(omegas.size()); ++n) {
          auto Sa     = nda::matrix<dcomplex>{Sa_n(n, r_all, r_all)};
          auto Yaa    = nda::matrix<dcomplex>{bare.G0_QQ(n, r_all, r_all)};
          auto K_QQsq = detail::apply_K(Sa, Yaa, bare.G0_QQ_sq(n, r_all, r_all)); // K · G0_QQ_sq
          dcomplex tr_G_inf = 0;
          for (auto j : range(e.size())) tr_G_inf += 1.0 / (omegas[n] + mu - e(j));
          remainder.data()(n) += w_k * (nda::trace(K_QQsq) + bare.G0_band_trace(n) - tr_G_inf);
        }
      }
    }
    // Each rank fills the (k, σ) slots of its k-chunk; summing after the all_reduce makes the Fermi part
    // independent of the rank and thread counts.
    fermi_k           = mpi::all_reduce(fermi_k, comm);
    double fermi_term = nda::sum(fermi_k);
    if (!dynamic) return fermi_term;
    remainder = mpi::all_reduce(remainder, comm);
    return fermi_term + real(detail::matsubara_sum_of_remainder(remainder));
  }

  // ------------------------------------------------------------------------------------
  /// Compute number of particles \f$ n = \sum f(\beta(\varepsilon(k) - μ)) \f$.
  double density_nk(one_body_elements_on_grid const &obe, double mu, double beta);

  // ------------------------------------------------------------------------------------
  /** @cond DOXYGEN_SKIP_THIS */
  /**
   * @brief  Compute the density of the lattice Green's function with a self-energy.
   *
   * @tparam Mesh The mesh type
   * @param obe one-body elements
   * @param mu chemical potential
   * @param Sigma_dynamic dynamic part of the embedded self-energy.
   * @param Sigma_static static part of the embedded self-energy.
   * @return density of the lattice Green's function
   */
  template <typename Mesh>
  double density_for_matrix_valued_impl(one_body_elements_on_grid const &obe, double mu, block2_gf<Mesh, matrix_valued> const &Sigma_dynamic,
                                        nda::array<nda::matrix<dcomplex>, 2> const &Sigma_static) {
    auto const &mesh  = Sigma_dynamic(0, 0).mesh();
    auto beta         = mesh.beta();
    auto remainder    = gf{mesh}; // Σ_{k,σ} w_k tr(G_k − G∞_k)(iω_n)
    auto fermi_k      = nda::zeros<double>(obe.H.n_k(), obe.C_space.n_sigma()); // w_k Σ_j f(β(e_kj − μ)), summed in (k, σ) order below
    auto Fermi        = [](double x) { return (x > 0 ? exp(-x) / (1 + exp(-x)) : 1 / (1 + exp(x))); };
    auto decomp       = get_struct(Sigma_dynamic).dims(r_all, 0) | tl::to<std::vector>();
    bool dynamic      = detail::detect_active_subspace(Sigma_dynamic, decomp).rank > 0;

    // Reuse the direct N_ν × N_ν inversion helper.  Returns a callable (k, σ) → gf on (mesh, {N_ν, N_ν}).
    auto glatt_at_k = detail::lattice_gf_at_k(obe, mu, Sigma_dynamic, Sigma_static);

    mpi::communicator comm = {};
#pragma omp parallel for collapse(2) reduction(gf_sum : remainder) default(none)                                                                    \
   shared(obe, mu, beta, mesh, Fermi, decomp, dynamic, Sigma_static, glatt_at_k, comm, r_all, fermi_k)
    for (auto k_idx : mpi::chunk(range(obe.H.n_k()), comm)) {
      for (auto sigma : range(obe.C_space.n_sigma())) {
        auto w_k = obe.H.k_weights(k_idx);

        // 1. H∞ = H_k + P_k† Σ_static P_k,  e = eig(H∞)
        // 2. Tr f(β(H∞ − μ)) = Σ_j f(β(e_j − μ))
        auto e           = nda::linalg::eigvalsh(detail::static_band_hamiltonian(obe, Sigma_static, decomp, k_idx, sigma, false));
        double fermi_acc = 0;
        for (auto j : range(e.size())) fermi_acc += Fermi(beta * (e(j) - mu));
        fermi_k(k_idx, sigma) = w_k * fermi_acc;

        if (!dynamic) continue;

        // 3. tr(G − G∞)(iω_n) = tr G(iω_n) − Σ_j 1/(iω_n + μ − e_j)
        auto G_band = glatt_at_k(k_idx, sigma); // gf on (mesh, {N_ν, N_ν})
        for (auto &&[n, w] : enumerate(mesh)) {
          dcomplex tr_G_inf = 0;
          for (auto j : range(e.size())) tr_G_inf += 1.0 / (dcomplex(w) + mu - e(j));
          remainder.data()(n) += w_k * (trace(G_band.data()(n, r_all, r_all)) - tr_G_inf);
        }
      }
    }
    // Each rank fills the (k, σ) slots of its k-chunk; summing after the all_reduce makes the Fermi part
    // independent of the rank and thread counts.
    fermi_k           = mpi::all_reduce(fermi_k, comm);
    double fermi_term = nda::sum(fermi_k);
    if (!dynamic) return fermi_term;
    remainder = mpi::all_reduce(remainder, comm);
    return fermi_term + real(detail::matsubara_sum_of_remainder(remainder));
  }
  /** @endcond */

  /**
   * @ingroup mu
   * @brief Find the chemical potenital from the local Green's function given a target density.
   *
   * @param target_density Total electron density.
   * @param obe One-body elements.
   * @param beta Inverse temperature (units 1/eV).
   * @param method Root finding method to use (default = `dichotomy`).
   * @param precision Precision to end search (default = 1e-5).
   * @param verbosity Printing of the root finder's progress (default = true).
   * @return Chemical potential corresponding to target density.
   */
  inline double find_chemical_potential(double const target_density, one_body_elements_on_grid const &obe, double beta,
                                        std::string method = "dichotomy", double precision = 1.e-5, bool verbosity = true) {
    mpi::communicator comm = {};
    std::function<double(double)> f = [&obe, beta](double x) { return density_nk(obe, x, beta); };
    return std::get<0>(triqs::experimental::utility::root_finder(method, f, 0.0, target_density, precision, 0.5, 1000, "Chemical Potential",
                                                                 "Total Density", verbosity && comm.rank() == 0));
  }

  /**
   * @ingroup mu
   * @brief Find the chemical potenital from the local Green's function and self-energy given a target density.
   *
   * @tparam Mesh The mesh type.
   * @param target_density Total electron density.
   * @param obe One-body elements.
   * @param Sigma_dynamic Dynamic part of the embedded self-energy.
   * @param Sigma_static Static part of the embedded self-energy.
   * @param method Root finding method to use (default = `dichotomy`).
   * @param precision Precision to end search (default = 1e-5).
   * @param verbosity Printing of the root finder's progress (default = true).
   * @return Chemical potential corresponding to target density.
   */
  template <typename Mesh>
  double find_chemical_potential(double const target_density, one_body_elements_on_grid const &obe,
                                 block2_gf<Mesh, matrix_valued> const &Sigma_dynamic, nda::array<nda::matrix<dcomplex>, 2> const &Sigma_static,
                                 std::string method = "dichotomy", double precision = 1.e-5, bool verbosity = true) {
    mpi::communicator comm = {};
    std::function<double(double)> f = [&obe, &Sigma_dynamic, &Sigma_static](double x) { return density(obe, x, Sigma_dynamic, Sigma_static); };
    return std::get<0>(triqs::experimental::utility::root_finder(method, f, 0.0, target_density, precision, 0.5, 1000, "Chemical Potential",
                                                                 "Total Density", verbosity && comm.rank() == 0));
  }

  /** @cond DOXYGEN_SKIP_THIS */
  template double density(one_body_elements_on_grid const &obe, double mu, block2_gf<imfreq, matrix_valued> const &Sigma_dynamic,
                          nda::array<nda::matrix<dcomplex>, 2> const &Sigma_static);
  template double density(one_body_elements_on_grid const &obe, double mu, block2_gf<dlr_imfreq, matrix_valued> const &Sigma_dynamic,
                          nda::array<nda::matrix<dcomplex>, 2> const &Sigma_static);
  template double find_chemical_potential(double const target_density, one_body_elements_on_grid const &obe,
                                          block2_gf<imfreq, matrix_valued> const &Sigma_dynamic,
                                          nda::array<nda::matrix<dcomplex>, 2> const &Sigma_static, std::string method = "dichotomy",
                                          double precision = 1.e-5, bool verbosity = true);
  template double find_chemical_potential(double const target_density, one_body_elements_on_grid const &obe,
                                          block2_gf<dlr_imfreq, matrix_valued> const &Sigma_dynamic,
                                          nda::array<nda::matrix<dcomplex>, 2> const &Sigma_static, std::string method = "dichotomy",
                                          double precision = 1.e-5, bool verbosity = true);
  /** @endcond */

} // namespace triqs::modest
