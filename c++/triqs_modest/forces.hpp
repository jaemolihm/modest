// Copyright (c) 2025--present, The Simons Foundation
// This file is part of TRIQS/modest and is licensed under the terms of GPLv3 or later.
// SPDX-License-Identifier: GPL-3.0-or-later
// See LICENSE in the root of this distribution for details.

#pragma once
#include <nda/nda.hpp>
#include <triqs/gfs.hpp>
#include <itertools/omp_chunk.hpp>
#include "./downfolding.hpp"
#include "./lattice_gf_helpers.hpp"
#include "utils/defs.hpp"
#include "utils/enumerate_slice.hpp"
#include "utils/gf_supp.hpp"
#include "utils/nda_supp.hpp"

namespace triqs::modest {

  //-------------------------------------------------------------------------------------------
  /**
   * @ingroup forces
   * @brief Pulay term \f$ \delta G^0_{QQ} \f$ in the active subspace.
   *
   * @details Active-active block of the bare projected-propagator derivative w.r.t. the projector,
   * built with the same flow as detail::compute_bare_projected's `G0_QQ`. With `Q = obe.P[active rows]`
   * and `δQ = δP[active rows]`:
   * \f[ \delta G^0_{QQ}(\delta, \omega, a, b) = \sum_\nu \mathrm{Dinv}(\omega, \nu)\,
   *     \big[ Q_{a\nu}\,\overline{\delta Q_{\delta b\nu}} + \delta Q_{\delta a\nu}\,\overline{Q_{b\nu}} \big]. \f]
   *
   * @param obe One-body elements (must contain delta_P projector derivatives).
   * @param mu Chemical potential.
   * @param k_idx K-point index.
   * @param sigma Spin index.
   * @param omegas Vector of complex frequencies.
   * @param A Active subspace (from detail::detect_active_subspace).
   * @return δG0_QQ array with shape [n_delta, n_omega, rank, rank].
   */
  nda::array<dcomplex, 4> compute_delta_G0_QQ(one_body_elements_on_grid const &obe, double mu, long k_idx, long sigma,
                                              std::vector<dcomplex> const &omegas, detail::active_subspace_t const &A);

  //-------------------------------------------------------------------------------------------
  /**
   * @ingroup forces
   * @brief Compute force contributions for a given k-point and spin (rank-reduced Woodbury).
   *
   * @details Per ω, the force trace reduces to the active subspace exactly as in density():
   * \f$ \mathrm{tr}\big( K \cdot \delta G^0_{QQ}[\delta] \big) \f$ with
   * \f$ K = \Sigma_a (I - G^0_{QQ}\,\Sigma_a)^{-1} \f$ = detail::apply_K.
   *
   * @tparam Mesh The mesh type.
   * @param obe One-body elements.
   * @param mu Chemical potential.
   * @param k_idx K-point index.
   * @param sigma Spin index.
   * @param Sigma_dynamic Dynamic part of the embedded self-energy.
   * @param Sigma_static Static part of the embedded self-energy.
   * @return Force contributions as a gf with target shape (n_delta,): data()(n, δ).
   */
  template <typename Mesh>
  gf<Mesh, tensor_valued<1>> force_contribution_k_sigma(one_body_elements_on_grid const &obe, double mu, long k_idx, long sigma,
                                        block2_gf<Mesh, matrix_valued> const &Sigma_dynamic,
                                        nda::array<nda::matrix<dcomplex>, 2> const &Sigma_static);

  // Explicit template instantiations for force_contribution_k_sigma
  extern template gf<imfreq, tensor_valued<1>> force_contribution_k_sigma(one_body_elements_on_grid const &obe, double mu, long k_idx, long sigma,
                                                        block2_gf<imfreq, matrix_valued> const &Sigma_dynamic,
                                                        nda::array<nda::matrix<dcomplex>, 2> const &Sigma_static);
  extern template gf<dlr_imfreq, tensor_valued<1>> force_contribution_k_sigma(one_body_elements_on_grid const &obe, double mu, long k_idx, long sigma,
                                                        block2_gf<dlr_imfreq, matrix_valued> const &Sigma_dynamic,
                                                        nda::array<nda::matrix<dcomplex>, 2> const &Sigma_static);

  //-------------------------------------------------------------------------------------------
  /**
   * @ingroup forces
   * @brief Compute force contributions from the lattice Green's function with a self-energy.
   *
   * Computes the correction term to forces (no Kohn-Sham term included): for each projector derivative δ,
   * \f$ F_\delta = -\partial_\delta \Omega \f$ at fixed ε, Σ and μ, with \f$ \Omega = -\frac{1}{\beta} \sum_n
   * \mathrm{Tr} \ln(-G^{-1}) \f$, i.e. with \f$ V_\delta(i\omega) = \delta P_\delta^\dagger \Sigma(i\omega) P + P^\dagger \Sigma(i\omega) \delta P_\delta \f$,
   * \f$ \Sigma = \Sigma_\mathrm{dynamic} + \Sigma_\mathrm{static} \f$,
   * \f[ F_\delta = -\sum_{k\sigma} w_k \frac{1}{\beta} \sum_n \mathrm{tr}\big( G_k(i\omega_n) V_\delta(i\omega_n) \big). \f]
   * The static part is exact: with \f$ H^\infty_k = \varepsilon_k + P_k^\dagger \Sigma_\mathrm{static} P_k = U \mathrm{diag}(e) U^\dagger \f$,
   * \f$ V^\infty_\delta = V_\delta|_{\Sigma_\mathrm{dynamic} = 0} \f$ and \f$ v_{\delta j} = (U^\dagger V^\infty_\delta U)_{jj} \f$,
   * \f[ F_\delta = -\sum_{k\sigma} w_k \Big[ \sum_j f(\beta(e_j - \mu))\, v_{\delta j}
   *     + \frac{1}{\beta} \sum_n \Big( \mathrm{tr}(G_k V_\delta)(i\omega_n) - \sum_j \frac{v_{\delta j}}{i\omega_n + \mu - e_j} \Big) \Big], \f]
   * where the first term is \f$ -\partial_\delta \Omega \f$ of the Hartree-Fock grand potential
   * \f$ -\frac{1}{\beta} \sum_j \ln(1 + e^{-\beta(e_j - \mu)}) \f$ and the remainder (force_contribution_k_sigma minus its
   * static counterpart) is summed without tail fit (detail::matsubara_sum_of_remainder) and skipped for
   * \f$ \Sigma_\mathrm{dynamic} \equiv 0 \f$. With \f$ \Sigma_\mathrm{dynamic} \approx \Sigma_1 / i\omega \f$, the remainder decays as
   * \f$ 1/\omega^3 \f$ when \f$ \delta P P^\dagger + P \delta P^\dagger = 0 \f$ (orthonormal projectors); otherwise
   * \f$ \mathrm{tr}(G\, \delta(P^\dagger \Sigma_\mathrm{dynamic} P)) \f$ adds \f$ \mathrm{tr}[\Sigma_1 \delta(P P^\dagger)] / (i\omega)^2 \f$ and the
   * plain sum converges as 1/n_iw.
   *
   * @tparam Mesh The mesh type.
   * @param obe One-body elements (must contain delta_P projector derivatives).
   * @param mu Chemical potential.
   * @param Sigma_dynamic Dynamic part of the embedded self-energy.
   * @param Sigma_static Static part of the embedded self-energy (Hermitian).
   * @return Force contributions as array of size [n_delta] where n_delta = n_atoms * 3.
   */
  template <typename Mesh>
  nda::array<double, 1> forces(one_body_elements_on_grid const &obe, double mu,
                                block2_gf<Mesh, matrix_valued> const &Sigma_dynamic,
                                nda::array<nda::matrix<dcomplex>, 2> const &Sigma_static);

  // Explicit template instantiations
  extern template nda::array<double, 1> forces(one_body_elements_on_grid const &obe, double mu,
                                                block2_gf<imfreq, matrix_valued> const &Sigma_dynamic,
                                                nda::array<nda::matrix<dcomplex>, 2> const &Sigma_static);
  extern template nda::array<double, 1> forces(one_body_elements_on_grid const &obe, double mu,
                                                block2_gf<dlr_imfreq, matrix_valued> const &Sigma_dynamic,
                                                nda::array<nda::matrix<dcomplex>, 2> const &Sigma_static);

} // namespace triqs::modest
