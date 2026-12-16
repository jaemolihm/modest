// Copyright (c) 2025--present, The Simons Foundation
// This file is part of TRIQS/modest and is licensed under the terms of GPLv3 or later.
// SPDX-License-Identifier: GPL-3.0-or-later
// See LICENSE in the root of this distribution for details.

#include "./forces.hpp"

namespace triqs::modest {

  // OMP reduction for the per-δ force accumulator gf (cf. gf_sum in density.hpp).
#pragma omp declare reduction(gf_sum : gf<imfreq, tensor_valued<1>> : omp_out += omp_in) initializer(omp_priv = gf{omp_orig.mesh(), omp_orig.target_shape()})
#pragma omp declare reduction(gf_sum : gf<dlr_imfreq, tensor_valued<1>> : omp_out += omp_in) initializer(omp_priv = gf{omp_orig.mesh(), omp_orig.target_shape()})

  // ===================================================================================
  // Pulay term δG0_QQ in the active subspace, built with the same flow as
  // detail::compute_bare_projected's G0_QQ (Dinv · index-tensor, one batched gemm per δ)
  // but one of the Q's is replaced by δQ = delta_P[active rows].
  // δG0_QQ(iδ, n, a, b) = Σ_ν P(a, ν) Dinv(n, ν) δP†(iδ, ν, b) + δP(a, ν) Dinv(n, ν) P†(iδ, ν, b)
  // and both P and δP are projected to the active subspace (nonzero rows of Σ_active).
  // ===================================================================================
  nda::array<dcomplex, 4> compute_delta_G0_QQ(one_body_elements_on_grid const &obe, double mu, long k_idx, long sigma,
                                             std::vector<dcomplex> const &omegas, detail::active_subspace_t const &A) {
    auto n_nu          = obe.H.N_nu(sigma, k_idx);
    auto R_nu          = nda::range(n_nu);
    auto rank          = A.rank;
    auto n_omega       = long(omegas.size());
    auto P_obe         = obe.P.P(sigma, k_idx);       // [M, n_nu]
    auto Hk            = obe.H.H(sigma, k_idx);        // Hk[nu, nu']
    auto const &active = A.c_indices;

    auto delta_P = obe.P.delta_P(sigma, k_idx); // optional<[n_delta, M, n_nu]>
    if (!delta_P.has_value()) { throw std::runtime_error("delta_P is not present in the projector. Cannot compute forces."); }
    auto n_delta = delta_P->shape()[0];

    // Dinv(n, ν) = 1/(ω_n + μ − ε_ν(k)).
    auto Dinv = nda::matrix<dcomplex>(n_omega, n_nu);
    for (auto n : range(n_omega))
      for (auto nu : R_nu) Dinv(n, nu) = 1.0 / (omegas[n] + mu - Hk(nu, nu));

    // Index tensor over band ν, batched over δ.  Q = obe.P[active rows], δQ = delta_P[active rows]:
    //   dQQ(δ, ν, a, b) = Q(a,ν)·conj(δQ(δ,b,ν)) + δQ(δ,a,ν)·conj(Q(b,ν))
    auto dQQ = nda::zeros<dcomplex>(n_delta, n_nu, rank, rank);
    for (auto delta_i : range(n_delta))
      for (auto a : range(rank))
        for (auto b : range(rank))
          for (auto nu : R_nu)
            dQQ(delta_i, nu, a, b) = P_obe(active[a], nu) * conj((*delta_P)(delta_i, active[b], nu))
                                   + (*delta_P)(delta_i, active[a], nu) * conj(P_obe(active[b], nu));

    // δG0_QQ(δ, n, a, b) = Σ_ν Dinv(n, ν) · dQQ(δ, ν, a, b) — one batched gemm per δ.
    auto dG0_QQ = nda::zeros<dcomplex>(n_delta, n_omega, rank, rank);
    if (rank > 0)
      for (auto delta_i : range(n_delta)) {
        auto dQQ_i    = dQQ(delta_i, r_all, r_all, r_all);
        auto dG0_QQ_i = dG0_QQ(delta_i, r_all, r_all, r_all);
        nda::blas::gemm(1, Dinv, detail::as_2d(dQQ_i), 0, detail::as_2d(dG0_QQ_i));
      }
    return dG0_QQ;
  }

  //-------------------------------------------------------------------------------------------
  // Compute force contributions for a given k-point and spin (rank-reduced Woodbury).
  template <typename Mesh>
  gf<Mesh, tensor_valued<1>> force_contribution_k_sigma(one_body_elements_on_grid const &obe, double mu, long k_idx, long sigma,
                                       block2_gf<Mesh, matrix_valued> const &Sigma_dynamic,
                                       nda::array<nda::matrix<dcomplex>, 2> const &Sigma_static) {

    auto const &mesh = Sigma_dynamic(0, 0).mesh();
    auto omegas      = mesh | tl::to<std::vector<dcomplex>>();

    // delta_P must be present for the Pulay term.
    auto delta_P = obe.P.delta_P(sigma, k_idx);
    if (!delta_P.has_value()) { throw std::runtime_error("delta_P is not present in the projector. Cannot compute forces."); }
    auto n_delta = delta_P->shape()[0];

    auto result = gf<Mesh, tensor_valued<1>>{mesh, {n_delta}};

    // Active subspace + block-diagonal Σ_active (Σ_total = Σ_dynamic + Σ_static), as in density().
    auto Sigma_total = detail::make_sigma_total(Sigma_dynamic, Sigma_static);
    auto decomp      = get_struct(Sigma_total).dims(r_all, 0) | tl::to<std::vector>();
    auto active      = detail::detect_active_subspace(Sigma_total, decomp);
    if (active.rank == 0) return result; // Σ ≡ 0 ⇒ no force correction.
    auto Sa_n = detail::compute_sigma_active(Sigma_total, active, sigma); // [n_w, rank, rank]

    // Bare G0_QQ (active block of P M₀⁻¹ P†) and the Pulay term δG0_QQ, both rank × rank.
    auto bare   = detail::compute_bare_projected(obe, obe.P, mu, k_idx, sigma, omegas, active);
    auto dG0_QQ = compute_delta_G0_QQ(obe, mu, k_idx, sigma, omegas, active);

    // Per ω: K = Σ_a · (I − G0_QQ · Σ_a)⁻¹ (apply_K); force contribution = tr(K · δG0_QQ[δ]).
    for (long n = 0; n < long(omegas.size()); ++n) {
      auto Sa  = nda::matrix<dcomplex>{Sa_n(n, r_all, r_all)};
      auto Yaa = nda::matrix<dcomplex>{bare.G0_QQ(n, r_all, r_all)};
      for (auto delta_i : range(n_delta)) {
        auto K_dQQ                = detail::apply_K(Sa, Yaa, dG0_QQ(delta_i, n, r_all, r_all)); // K · δG0_QQ[δ]
        result.data()(n, delta_i) = nda::trace(K_dQQ);
      }
    }
    return result;
  }

  //-------------------------------------------------------------------------------------------
  /**
   * @brief Compute force contributions from the lattice Green's function with a self-energy, splitting off the static Σ.
   *
   * Per δ, with V_δ(iω) = δP_δ† Σ(iω) P + P† Σ(iω) δP_δ, Σ = Σ_dynamic + Σ_static, V∞_δ = V_δ at Σ_dynamic = 0 and
   * H∞ = diag(ε) + P† Σ_static P = U diag(e) U†:
   *   F_δ = −Σ_{k,σ} w_k [ Σ_j f(β(e_j − μ)) v_δj + (1/β) Σ_n ( tr(G V_δ)(iω_n) − Σ_j v_δj / (iω_n + μ − e_j) ) ],
   *   v_δj = (U† V∞_δ U)_jj,
   * where tr(G V_δ) is force_contribution_k_sigma; the remainder is skipped for Σ_dynamic ≡ 0.
   */
  template <typename Mesh>
  nda::array<double, 1> forces(one_body_elements_on_grid const &obe, double mu,
                               block2_gf<Mesh, matrix_valued> const &Sigma_dynamic,
                               nda::array<nda::matrix<dcomplex>, 2> const &Sigma_static) {

    // Check for matrix-valued case
    if (obe.H.matrix_valued) { throw std::runtime_error("Matrix-valued Hamiltonian not supported for forces calculation."); }

    // Check if delta_P exists
    auto test_delta_P = obe.P.delta_P(0, 0);
    if (!test_delta_P.has_value()) { throw std::runtime_error("delta_P is not present in the projector. Cannot compute forces."); }

    auto n_delta     = test_delta_P->shape()[0];
    auto n_sigma     = Sigma_dynamic.size2();
    auto n_k         = obe.H.n_k();
    auto const &mesh = Sigma_dynamic(0, 0).mesh();
    detail::require_full_matsubara_mesh(mesh, "forces");
    double beta      = mesh.beta();
    auto omegas      = mesh | tl::to<std::vector<dcomplex>>();
    auto decomp      = get_struct(Sigma_dynamic).dims(r_all, 0) | tl::to<std::vector>();
    bool dynamic     = detail::detect_active_subspace(Sigma_dynamic, decomp).rank > 0;

    // fermi_k(k, σ, δ) = w_k Σ_j f(β(e_j − μ)) v_δj, filled per (k, σ) slot and summed in (k, σ) order after the all_reduce
    // (independent of the rank and thread counts); remainder(n, δ) = Σ_{k,σ} w_k [tr(G V_δ) − Σ_j v_δj / (iω_n + μ − e_j)],
    // summed by the declared OMP reduction, then over the MPI ranks.
    auto fermi_k           = nda::zeros<dcomplex>(n_k, n_sigma, n_delta);
    auto remainder         = gf<Mesh, tensor_valued<1>>{mesh, {n_delta}};
    mpi::communicator comm = {}; // for now using default comm in MPI

#pragma omp parallel for collapse(2) reduction(gf_sum : remainder) default(none)                                                                    \
   shared(n_k, comm, n_sigma, n_delta, obe, mu, beta, omegas, decomp, dynamic, Sigma_dynamic, Sigma_static, r_all, fermi_k)
    for (auto k_idx : mpi::chunk(range(n_k), comm)) {
      for (auto sigma : range(n_sigma)) {
        auto w_k     = obe.H.k_weights(k_idx);
        auto N_nu_k  = obe.H.N_nu(sigma, k_idx);
        auto P_full  = obe.P.P(sigma, k_idx);
        auto delta_P = *obe.P.delta_P(sigma, k_idx); // [n_delta, M, N_ν]

        // 1. H∞ = diag(ε_k) + P† Σ_static P = U diag(e) U†
        auto [e, U] = nda::linalg::eigh(detail::static_band_hamiltonian(obe, Sigma_static, decomp, k_idx, sigma, true));

        // 2. v_δj = Σ_α [ (δP_α U)† Σ_static,α (P_α U) + (P_α U)† Σ_static,α (δP_α U) ]_jj
        auto v = nda::matrix<dcomplex>(nda::zeros<dcomplex>(n_delta, N_nu_k));
        for (auto &&[alpha, R] : enumerated_sub_slices(decomp)) {
          auto const &S_alpha = Sigma_static(alpha, sigma);
          auto A              = nda::matrix<dcomplex>{P_full(R, r_all) * U};
          auto SA             = nda::matrix<dcomplex>{S_alpha * A};
          for (auto delta_i : range(n_delta)) {
            auto B  = nda::matrix<dcomplex>{nda::matrix_const_view<dcomplex>{delta_P(delta_i, R, r_all)} * U};
            auto SB = nda::matrix<dcomplex>{S_alpha * B};
            for (auto a : range(A.extent(0)))
              for (auto j : range(N_nu_k)) v(delta_i, j) += conj(B(a, j)) * SA(a, j) + conj(A(a, j)) * SB(a, j);
          }
        }

        // 3. fermi_k(k, σ, δ) = w_k Σ_j f(β(e_j − μ)) v_δj
        for (auto delta_i : range(n_delta))
          for (auto j : range(N_nu_k)) fermi_k(k_idx, sigma, delta_i) += w_k * detail::fermi(beta * (e(j) - mu)) * v(delta_i, j);

        if (!dynamic) continue;

        // 4. remainder(n, δ) += w_k [ tr(G V_δ)(iω_n) − Σ_j D(n, j) v_δj ],  D(n, j) = 1/(iω_n + μ − e_j)
        auto contrib = force_contribution_k_sigma(obe, mu, k_idx, sigma, Sigma_dynamic, Sigma_static);
        auto D       = nda::matrix<dcomplex>(long(omegas.size()), N_nu_k);
        for (long n = 0; n < long(omegas.size()); ++n)
          for (auto j : range(N_nu_k)) D(n, j) = 1.0 / (omegas[n] + mu - e(j));
        auto D_v = nda::matrix<dcomplex>{D * transpose(v)}; // (n_ω, n_δ)
        for (long n = 0; n < long(omegas.size()); ++n)
          for (auto delta_i : range(n_delta)) remainder.data()(n, delta_i) += w_k * (contrib.data()(n, delta_i) - D_v(n, delta_i));
      }
    }
    fermi_k = mpi::all_reduce(fermi_k, comm);
    if (dynamic) remainder = mpi::all_reduce(remainder, comm);

    // 5. F_δ = −Re[ Σ_{k,σ} fermi_k(k, σ, δ) + (1/β) Σ_n remainder(n, δ) ]
    auto result = nda::zeros<double>(n_delta);
    for (auto delta_i : range(n_delta)) {
      dcomplex total = 0;
      for (auto k_idx : range(n_k))
        for (auto sigma : range(n_sigma)) total += fermi_k(k_idx, sigma, delta_i);
      if (dynamic) {
        auto g   = gf<Mesh, scalar_valued>{mesh};
        g.data() = remainder.data()(r_all, delta_i);
        total += detail::matsubara_sum_of_remainder(g);
      }
      result(delta_i) = -real(total);
    }
    return result;
  }

  // ------------------------------------------------------------------------------------
  // Explicit template instantiations
  template gf<imfreq, tensor_valued<1>> force_contribution_k_sigma(one_body_elements_on_grid const &obe, double mu, long k_idx, long sigma,
                                                 block2_gf<imfreq, matrix_valued> const &Sigma_dynamic,
                                                 nda::array<nda::matrix<dcomplex>, 2> const &Sigma_static);
  template gf<dlr_imfreq, tensor_valued<1>> force_contribution_k_sigma(one_body_elements_on_grid const &obe, double mu, long k_idx, long sigma,
                                                 block2_gf<dlr_imfreq, matrix_valued> const &Sigma_dynamic,
                                                 nda::array<nda::matrix<dcomplex>, 2> const &Sigma_static);

  template nda::array<double, 1> forces(one_body_elements_on_grid const &obe, double mu,
                                        block2_gf<imfreq, matrix_valued> const &Sigma_dynamic,
                                        nda::array<nda::matrix<dcomplex>, 2> const &Sigma_static);
  template nda::array<double, 1> forces(one_body_elements_on_grid const &obe, double mu,
                                        block2_gf<dlr_imfreq, matrix_valued> const &Sigma_dynamic,
                                        nda::array<nda::matrix<dcomplex>, 2> const &Sigma_static);

} // namespace triqs::modest
