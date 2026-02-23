#pragma once
/**
 * @file pov.h
 * @brief Start the POV rendering thread.
 */

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Start the POV render loop thread.
 *
 * Create the thread once; subsequent calls return without side effects.
 *
 * @return 0 on success, negative errno on failure.
 */
int pov_start(void);

#ifdef __cplusplus
}
#endif
