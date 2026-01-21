#include "kernels.h"
#include "random.h"
#include "types.h"
#include <SDL2/SDL_surface.h>
#include <time.h>

#include <cblas.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

// -----------------------------------------------------------------------------
// Petites primitives vectorielles (inline pour aider l’assembleur)
// -----------------------------------------------------------------------------
static inline vector
add_vectors (vector a, vector b)
{
  vector r;
  r.x = a.x + b.x;
  r.y = a.y + b.y;
  return r;
}

static inline vector
scale_vector (f64 b, vector a)
{
  vector r;
  r.x = b * a.x;
  r.y = b * a.y;
  return r;
}

static inline vector
sub_vectors (vector a, vector b)
{
  vector r;
  r.x = a.x - b.x;
  r.y = a.y - b.y;
  return r;
}

static inline f64
mod (vector a)
{
  return sqrt (a.x * a.x + a.y * a.y);
}

// -----------------------------------------------------------------------------
// Init system
// -----------------------------------------------------------------------------
void
init_system (i32 nbodies, f64 *masses, vector *positions, vector *velocities)
{
  srand (time (NULL));

  for (i32 i = 0; i < nbodies; i++)
    {
      masses[i] = 5;

      positions[i].x = randxy (10, DIM_WINDOW);
      positions[i].y = randxy (10, DIM_WINDOW);

      velocities[i].x = randreal ();
      velocities[i].y = randreal ();
    }
}

// -----------------------------------------------------------------------------
// Collisions : compare dist2 (pas de sqrt) + i<j
// -----------------------------------------------------------------------------
void
resolve_collisions (i32 nbodies, vector *positions, vector *velocities)
{
  const f64 collision_dist = 10.0;
  const f64 collision_dist2 = collision_dist * collision_dist;

  for (i32 i = 0; i < nbodies; i++)
    {
      const f64 xi = positions[i].x;
      const f64 yi = positions[i].y;

      for (i32 j = i + 1; j < nbodies; j++)
        {
          const f64 dx = positions[j].x - xi;
          const f64 dy = positions[j].y - yi;

          const f64 dist2 = dx * dx + dy * dy;

          if (dist2 < collision_dist2)
            {
              vector tmp = velocities[i];
              velocities[i] = velocities[j];
              velocities[j] = tmp;
            }
        }
    }
}

// -----------------------------------------------------------------------------
// Accelerations : version "assembleur-max" (paires i<j + softening>0 + builtin sqrt)
//
// IMPORTANT : pas de __builtin_assume (pas supporté par GCC), sinon erreur link.
// -----------------------------------------------------------------------------
static inline void
compute_accelerations_opt (i32 nbodies,
                           vector *restrict accelerations,
                           const f64 *restrict masses,
                           const vector *restrict positions)
{
  const f64 G = (f64)GRAVITY;

  // softening STRICTEMENT > 0 => r2 toujours > 0
  // (sert à stabiliser et aide à éviter les chemins rares sqrt@PLT avec bons flags)
  const f64 soft2 = 1e-12;

  // Reset accel (souvent vectorisé par GCC)
  for (i32 i = 0; i < nbodies; i++)
    {
      accelerations[i].x = 0.0;
      accelerations[i].y = 0.0;
    }

  // Calcul par paires i<j (symétrie : 1 interaction calculée une seule fois)
  for (i32 i = 0; i < nbodies - 1; i++)
    {
      const f64 xi = positions[i].x;
      const f64 yi = positions[i].y;
      const f64 mi = masses[i];

#if defined(__GNUC__)
      // petit hint cache (optionnel)
      __builtin_prefetch (&positions[i + 1], 0, 1);
#endif

      for (i32 j = i + 1; j < nbodies; j++)
        {
          const f64 dx = positions[j].x - xi;
          const f64 dy = positions[j].y - yi;

          // r2 toujours strictement positif grâce à soft2
          const f64 r2 = dx * dx + dy * dy + soft2;

          // builtin sqrt (encourage vsqrtsd au lieu d'un appel libm, avec bons flags)
          const f64 invDist  = 1.0 / __builtin_sqrt (r2);
          const f64 invDist2 = invDist * invDist;
          const f64 invDist3 = invDist * invDist2;

          const f64 s_i = (G * masses[j]) * invDist3;
          const f64 s_j = (G * mi)        * invDist3;

          // a_i += s_i * r_ij
          accelerations[i].x += s_i * dx;
          accelerations[i].y += s_i * dy;

          // a_j -= s_j * r_ij
          accelerations[j].x -= s_j * dx;
          accelerations[j].y -= s_j * dy;
        }
    }
}

// wrapper public (signature imposée)
void
compute_accelerations (i32 nbodies, vector *accelerations, f64 *masses,
                       vector *positions)
{
  compute_accelerations_opt (nbodies, accelerations, masses, positions);
}

// -----------------------------------------------------------------------------
// Velocities : update simple (vectorisable)
// -----------------------------------------------------------------------------
static inline void
compute_velocities_opt (i32 nbodies,
                        vector *restrict velocities,
                        const vector *restrict accelerations)
{
  for (i32 i = 0; i < nbodies; i++)
    {
      velocities[i].x += accelerations[i].x;
      velocities[i].y += accelerations[i].y;
    }
}

void
compute_velocities (i32 nbodies, vector *velocities, vector *accelerations)
{
  compute_velocities_opt (nbodies, velocities, accelerations);
}

// -----------------------------------------------------------------------------
// Position wrapping : inline pour éviter overhead
// -----------------------------------------------------------------------------
static inline vector
check_position_inline (vector a)
{
  if (a.x < 0.0)
    a.x += DIM_WINDOW;
  else if (a.x >= DIM_WINDOW)
    a.x -= DIM_WINDOW;

  if (a.y < 0.0)
    a.y += DIM_WINDOW;
  else if (a.y >= DIM_WINDOW)
    a.y -= DIM_WINDOW;

  return a;
}

vector
check_position (vector a)
{
  // garde API publique
  return check_position_inline (a);
}

// -----------------------------------------------------------------------------
// Positions
// -----------------------------------------------------------------------------
static inline void
compute_positions_opt (i32 nbodies,
                       vector *restrict positions,
                       const vector *restrict velocities,
                       const vector *restrict accelerations)
{
  for (i32 i = 0; i < nbodies; i++)
    {
      // p(t1) = p(t0) + ( v(t0) + a(t1)/2 )
      const f64 dx = velocities[i].x + 0.5 * accelerations[i].x;
      const f64 dy = velocities[i].y + 0.5 * accelerations[i].y;

      vector p;
      p.x = positions[i].x + dx;
      p.y = positions[i].y + dy;

      positions[i] = check_position_inline (p);
    }
}

void
compute_positions (i32 nbodies, vector *positions, vector *velocities,
                   vector *accelerations)
{
  compute_positions_opt (nbodies, positions, velocities, accelerations);
}

// -----------------------------------------------------------------------------
// Simulate
// -----------------------------------------------------------------------------
void
simulate (i32 nbodies, f64 *masses, vector *positions, vector *velocities,
          vector *accelerations)
{
  compute_accelerations (nbodies, accelerations, masses, positions);
  compute_positions (nbodies, positions, velocities, accelerations);
  compute_velocities (nbodies, velocities, accelerations);
  resolve_collisions (nbodies, positions, velocities);
}

// -----------------------------------------------------------------------------
// Free memory
// -----------------------------------------------------------------------------
void
free_memory (i32 nbodies, f64 *masses, vector *positions, vector *velocities,
             vector *accelerations)
{
  (void)nbodies;
  free (positions);
  free (velocities);
  free (accelerations);
  free (masses);
}
