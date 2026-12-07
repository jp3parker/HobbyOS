#include <stdint.h>

#include <kernel/donut.h>
#include <kernel/mesh.h>
#include <kernel/renderer.h>
#include <kernel/timer.h>
#include <kernel/torus.h>
#include <kernel/perf.h>

enum {
	TORUS_MAJOR_SEGMENTS = 64,
	TORUS_MINOR_SEGMENTS = 24,
	TORUS_VERTEX_COUNT = TORUS_MAJOR_SEGMENTS * TORUS_MINOR_SEGMENTS,
	TORUS_TRIANGLE_COUNT = TORUS_MAJOR_SEGMENTS * TORUS_MINOR_SEGMENTS * 2,
};

static struct mesh_vertex torus_vertices[TORUS_VERTEX_COUNT];
static struct mesh_triangle torus_triangles[TORUS_TRIANGLE_COUNT];

static uint32_t donut_material(float u, float v, float light) {
	(void)u;
	(void)v;
	unsigned int value = (unsigned int)(255.0f * light);
	if (value > 255U) value = 255U;
	return ((uint32_t)value << 16) | ((uint32_t)value << 8) | (uint32_t)value;
}

void donut_demo_run(void) {
	perf_initialize();
	float x_angle = 0.65f;
	float y_angle = 0.0f;
	float z_angle = 0.0f;
	uint32_t next_frame = timer_ticks();
	struct mesh torus;
	const struct torus_desc torus_desc = {
		.major_radius = 1.65f,
		.tube_radius = 0.65f,
		.major_segments = TORUS_MAJOR_SEGMENTS,
		.minor_segments = TORUS_MINOR_SEGMENTS
	};

	if (!torus_build(&torus_desc,
		torus_vertices, TORUS_VERTEX_COUNT,
		torus_triangles, TORUS_TRIANGLE_COUNT,
		&torus)) {
		return;
	}

	renderer_initialize();
	for (;;) {
		perf_frame_begin();
		renderer_render_mesh(&torus, x_angle, y_angle, z_angle, donut_material);
		x_angle += 0.012f;
		y_angle += 0.035f;
		z_angle += 0.018f;
		next_frame += 2U;
		uint64_t wait_start = perf_begin();
		timer_wait_until(next_frame);
		perf_end(PERF_WAIT, wait_start);
		if ((int32_t)(next_frame - timer_ticks()) < -2) {
			next_frame = timer_ticks();
		}
		perf_frame_end();
	}
}
