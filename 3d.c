#include <stdlib.h>
#include <stdio.h>
#include <math.h>
#include <string.h>
#include <stdarg.h>
#include <stdint.h>
#include <time.h>
#include <limits.h>
#include <sys/stat.h>
#ifdef _WIN32
#include <direct.h>
#define mkdir(path, mode) _mkdir(path)
#endif
#include <notcurses/notcurses.h>
#include "palette.h"
#include "CAM-curses-ascii-matcher/CAM.h"
#include "menu.h"
#include "3d.h"

#define ORIENT_FRAMES 5

#ifndef M_PI

#define M_PI 3.14159265358979323846

#endif

#define VERSION "1.2-av.1"

static void log_line(const char *format, ...);

struct notcurses *nc;
struct ncplane *cube_plane;
unsigned int term_rows;
unsigned int term_cols;
unsigned int z_buffer_cols;
unsigned int z_buffer_lines;

CAM_screen *screen;
double **z_buffer;
double normal_constant;
double fov_constant;
//How much taller a pixel of the screen is than it is wide, inverted: screen
//y is scaled by this so the cube comes out square on any terminal font
double y_scale = 1;
vec3 normal;
rubiks_cube r_cube;
unsigned int scramble_moves_left = 0;
orientation current_orientation = (orientation) {.real = 0, .i = 0, .j = 0, .k = 1};

unsigned char faces[6][8] = {{0, 1, 2, 5, 8, 7, 6, 3}, {17, 20, 23, 24, 25, 22, 19, 18}, {23, 20, 17, 9, 0, 3, 6, 14}, {19, 22, 25, 16, 8, 5, 2, 11}, {0, 9, 17, 18, 19, 11, 2, 1}, {6, 7, 8, 16, 25, 24, 23, 14}};
unsigned char faces_middles[6][4] = {{1, 5, 7, 3}, {20, 24, 22, 18}, {9, 3, 14, 20}, {11, 22, 16, 5}, {1, 9, 18, 11}, {7, 16, 24, 14}};
unsigned char faces_corners[6][4] = {{0, 2, 8, 6}, {17, 23, 25, 19}, {6, 23, 17, 0}, {8, 2, 19, 25}, {2, 0, 17, 19}, {6, 8, 25, 23}};
unsigned char faces_centers[6] = {4, 21, 12, 13, 10, 15};
vec3 face_vectors[6] = {(vec3) {.x = 0, .y = 1, .z = 0}, (vec3) {.x = 0, .y = -1, .z = 0}, (vec3) {.x = 1, .y = 0, .z = 0}, (vec3) {.x = -1, .y = 0, .z = 0}, (vec3) {.x = 0, .y = 0, .z = -1}, (vec3) {.x = 0, .y = 0, .z = 1}};
unsigned char animation_face;
unsigned char animation_frame;
unsigned char animation_direction;

unsigned char reorient_frame;
orientation reorient_orientation;
orientation original_orientation;

vec3 corner_vectors[4] = {
	(vec3) {.x = -1, .y = 1, .z = -1},
	(vec3) {.x = -1, .y = 1, .z = 1},
	(vec3) {.x = 1, .y = 1, .z = -1},
	(vec3) {.x = 1, .y = 1, .z = 1}
};

vec3 edge_vectors[6] = {
	(vec3) {.x = 0, .y = 1, .z = -1},
	(vec3) {.x = 0, .y = 1, .z = 1},
	(vec3) {.x = 1, .y = 1, .z = 0},
	(vec3) {.x = -1, .y = 1, .z = 0},
	(vec3) {.x = 1, .y = 0, .z = -1},
	(vec3) {.x = -1, .y = 0, .z = -1}
};

vec3 cross(vec3 a, vec3 b){
	vec3 output;

	output.x = a.y*b.z - a.z*b.y;
	output.y = a.z*b.x - a.x*b.z;
	output.z = a.x*b.y - a.y*b.x;

	return output;
}

double dot(vec3 a, vec3 b){
	return a.x*b.x + a.y*b.y + a.z*b.z;
}

vec3 subtract(vec3 a, vec3 b){
	return (vec3) {.x = a.x - b.x, .y = a.y - b.y, .z = a.z - b.z};
}

vec3 add(vec3 a, vec3 b){
	return (vec3) {.x = a.x + b.x, .y = a.y + b.y, .z = a.z + b.z};
}

orientation normalize_quaternion(orientation a){
	orientation output;
	double length;

	length = sqrt(a.real*a.real + a.i*a.i + a.j*a.j + a.k*a.k);
	output.real = a.real/length;
	output.i = a.i/length;
	output.j = a.j/length;
	output.k = a.k/length;

	return output;
}

orientation positive_orientation(orientation a){
	return (orientation) {.real = fabs(a.real), .i = fabs(a.i), .j = fabs(a.j), .k = fabs(a.k)};
}

orientation multiply_quaternions(orientation a, orientation b){
	orientation output;

	output.real = a.real*b.real - a.i*b.i - a.j*b.j - a.k*b.k;
	output.i = a.real*b.i + a.i*b.real + a.j*b.k - a.k*b.j;
	output.j = a.real*b.j - a.i*b.k + a.j*b.real + a.k*b.i;
	output.k = a.real*b.k + a.i*b.j - a.j*b.i + a.k*b.real;

	return output;
}

orientation inverse_quaternion(orientation a){
	double d;

	d = a.real*a.real + a.i*a.i + a.j*a.j + a.k*a.k;
	return (orientation) {.real = a.real/d, .i = -a.i/d, .j = -a.j/d, .k = -a.k/d};
}

vec3 apply_orientation(vec3 v, orientation q){
	orientation p;
	orientation r;

	p.real = 0;
	p.i = v.x;
	p.j = v.y;
	p.k = v.z;
	r = multiply_quaternions(multiply_quaternions(q, p), inverse_quaternion(q));
	return (vec3) {.x = r.i, .y = r.j, .z = r.k};
}

orientation create_orientation(vec3 v, double angle){
	double d;

	d = sqrt(v.x*v.x + v.y*v.y + v.z*v.z);
	return (orientation) {.real = cos(angle/2), .i = v.x*sin(angle/2)/d, .j = v.y*sin(angle/2)/d, .k = v.z*sin(angle/2)/d};
}

double orientation_inner_product(orientation a, orientation b){
	return a.real*b.real + a.i*b.i + a.j*b.j + a.k*b.k;
}

double orientation_score(orientation a, orientation b){
	double prod;

	prod = orientation_inner_product(a, b);
	return acos(2*prod*prod - 1);
}

orientation average_orientations(orientation a, orientation b, double weight){
	return (orientation) {.real = a.real*weight + b.real*(1 - weight), .i = a.i*weight + b.i*(1 - weight), .j = a.j*weight + b.j*(1 - weight), .k = a.k*weight + b.k*(1 - weight)};
}

orientation orientation_from_to(vec3 a, vec3 b){
	orientation output;
	double a_len_squared;
	double b_len_squared;
	double d;
	vec3 c;

	d = dot(a, b);
	if(d < -0.9999)
		return (orientation) {.real = 0, .i = 1, .j = 0, .k = 0};
	c = cross(a, b);
	output.i = c.x;
	output.j = c.y;
	output.k = c.z;
	a_len_squared = dot(a, a);
	b_len_squared = dot(b, b);
	output.real = sqrt(a_len_squared*b_len_squared) + d;

	return normalize_quaternion(output);
}

unsigned char create_z_buffer(){
	unsigned int i;
	unsigned int j;

	//One depth per pixel of the screen being drawn into
	z_buffer_cols = screen->width;
	z_buffer_lines = screen->height;

	z_buffer = malloc(sizeof(double *)*z_buffer_cols);
	if(!z_buffer){
		return 1;
	}
	for(i = 0; i < z_buffer_cols; i++){
		z_buffer[i] = malloc(sizeof(double)*z_buffer_lines);
		if(!z_buffer[i]){
			for(j = 0; j < i; j++){
				free(z_buffer[j]);
			}
			free(z_buffer);
			return 1;
		}
		for(j = 0; j < z_buffer_lines; j++){
			z_buffer[i][j] = INFINITY;
		}
	}

	return 0;
}

void clear_z_buffer(){
	unsigned int i;
	unsigned int j;

	for(i = 0; i < z_buffer_cols; i++){
		for(j = 0; j < z_buffer_lines; j++){
			z_buffer[i][j] = INFINITY;
		}
	}
}

void free_z_buffer(){
	unsigned int i;
	if(!z_buffer){
		return;
	}
	for(i = 0; i < z_buffer_cols; i++){
		free(z_buffer[i]);
	}
	free(z_buffer);
	z_buffer = NULL;
}

vec2 get_point_3D(CAM_screen *s, vec3 p){
	vec2 output;

	output.x = p.x*fov_constant/p.z + ((double) s->width)/2;
	output.y = p.y*fov_constant*y_scale/p.z + ((double) s->height)/2;

	return output;
}

unsigned char pixel_handler(unsigned int x, unsigned int y, unsigned char color){
	double z3d;

	z3d = normal_constant*fov_constant/dot(normal, (vec3) {.x = x - ((double) screen->width)/2, .y = (y - ((double) screen->height)/2)/y_scale, .z = fov_constant});
	if(z_buffer[x][y] >= z3d){
		z_buffer[x][y] = z3d;
		return 1;
	} else {
		return 0;
	}
}

void create_cube(shape *s, vec3 center, double width, unsigned char color0, unsigned char color1, unsigned char color2, unsigned char color3, unsigned char color4, unsigned char color5){
	vec3 p0, p1, p2, p3, p4, p5, p6, p7;

	s->num_triangles = 12;
	s->triangles = malloc(sizeof(triangle)*12);
	if(!s->triangles){
		return;
	}

	p0 = (vec3) {.x = -width/2, .y = width/2, .z = -width/2};
	p1 = (vec3) {.x = width/2, .y = width/2, .z = -width/2};
	p2 = (vec3) {.x = width/2, .y = width/2, .z = width/2};
	p3 = (vec3) {.x = -width/2, .y = width/2, .z = width/2};
	p4 = (vec3) {.x = -width/2, .y = -width/2, .z = -width/2};
	p5 = (vec3) {.x = width/2, .y = -width/2, .z = -width/2};
	p6 = (vec3) {.x = width/2, .y = -width/2, .z = width/2};
	p7 = (vec3) {.x = -width/2, .y = -width/2, .z = width/2};

	s->triangles[0] = (triangle) {.p0 = p1, .p1 = p0, .p2 = p2, .color = color0};
	s->triangles[1] = (triangle) {.p0 = p3, .p1 = p2, .p2 = p0, .color = color0};
	s->triangles[2] = (triangle) {.p0 = p4, .p1 = p5, .p2 = p6, .color = color1};
	s->triangles[3] = (triangle) {.p0 = p6, .p1 = p7, .p2 = p4, .color = color1};
	s->triangles[4] = (triangle) {.p0 = p0, .p1 = p1, .p2 = p4, .color = color4};
	s->triangles[5] = (triangle) {.p0 = p1, .p1 = p5, .p2 = p4, .color = color4};
	s->triangles[6] = (triangle) {.p0 = p3, .p1 = p7, .p2 = p2, .color = color5};
	s->triangles[7] = (triangle) {.p0 = p7, .p1 = p6, .p2 = p2, .color = color5};
	s->triangles[8] = (triangle) {.p0 = p0, .p1 = p4, .p2 = p7, .color = color2};
	s->triangles[9] = (triangle) {.p0 = p7, .p1 = p3, .p2 = p0, .color = color2};
	s->triangles[10] = (triangle) {.p0 = p1, .p1 = p2, .p2 = p5, .color = color3};
	s->triangles[11] = (triangle) {.p0 = p5, .p1 = p2, .p2 = p6, .color = color3};

	s->center = center;
	s->shape_orientation = (orientation) {.real = 1, .i = 0, .j = 0, .k = 0};
};

void apply_orientation_triangle(triangle *t, orientation p){
	t->p0 = apply_orientation(t->p0, p);
	t->p1 = apply_orientation(t->p1, p);
	t->p2 = apply_orientation(t->p2, p);
}

void apply_orientation_shape(shape *s){
	unsigned int i;

	for(i = 0; i < s->num_triangles; i++){
		apply_orientation_triangle(s->triangles + i, s->shape_orientation);
	}

	s->shape_orientation = (orientation) {.real = 1, .i = 0, .j = 0, .k = 0};
}

void draw_triangle_3D(CAM_screen *s, triangle t, orientation p, vec3 center){
	vec3 p0;
	vec3 p1;
	vec3 p2;
	vec2 screen_p0;
	vec2 screen_p1;
	vec2 screen_p2;

	p0 = add(center, apply_orientation(t.p0, p));
	p1 = add(center, apply_orientation(t.p1, p));
	p2 = add(center, apply_orientation(t.p2, p));

	screen_p0 = get_point_3D(s, p0);
	screen_p1 = get_point_3D(s, p1);
	screen_p2 = get_point_3D(s, p2);

	normal = cross(subtract(p0, p1), subtract(p0, p2));
	if(dot(normal, p0) < 0){
		normal_constant = dot(normal, p0);

		CAM_set_pixel_handler(pixel_handler);
		CAM_triangle(s, screen_p0.x, screen_p0.y, screen_p1.x, screen_p1.y, screen_p2.x, screen_p2.y, t.color);
		CAM_unset_pixel_handler();
	}
}

void draw_shape_3D(CAM_screen *screen, shape s){
	unsigned int i;

	for(i = 0; i < s.num_triangles; i++){
		draw_triangle_3D(screen, s.triangles[i], s.shape_orientation, s.center);
	}
}

void translate_triangle(triangle *t, vec3 translation){
	t->p0 = add(t->p0, translation);
	t->p1 = add(t->p1, translation);
	t->p2 = add(t->p2, translation);
}

void translate_shape(shape *s, vec3 translation){
	unsigned int i;

	for(i = 0; i < s->num_triangles; i++){
		translate_triangle(s->triangles + i, translation);
	}
}

void rotate_cube(orientation p){
	unsigned char i;

	for(i = 0; i < 26; i++){
		r_cube.cubies[i].shape_orientation = multiply_quaternions(p, r_cube.cubies[i].shape_orientation);
	}
}

void render_cube(){
	unsigned char i;

	for(i = 0; i < 26; i++){
		draw_shape_3D(screen, r_cube.cubies[i]);
	}
}

unsigned char get_face(orientation p, vec3 v){
	vec3 transformed_vector;
	double best_product;
	double product;
	unsigned char best_face;
	unsigned char face;

	transformed_vector = apply_orientation(v, inverse_quaternion(p));
	for(face = 0; face < 6; face++){
		product = dot(transformed_vector, face_vectors[face]);
		if(!face || product < best_product){
			best_face = face;
			best_product = product;
		}
	}

	return best_face;
}

void do_animation_frame(orientation current_orientation){
	unsigned char i;
	orientation rotation;
	shape temp_shape;

	if(animation_frame < 10){
		animation_frame++;
		if(!animation_direction){
			rotation = create_orientation(apply_orientation(face_vectors[animation_face], current_orientation), M_PI/20);
		} else {
			rotation = create_orientation(apply_orientation(face_vectors[animation_face], current_orientation), -M_PI/20);
		}
		for(i = 0; i < 8; i++){
			r_cube.cubies[faces[animation_face][i]].shape_orientation = multiply_quaternions(rotation, r_cube.cubies[faces[animation_face][i]].shape_orientation);
		}
		r_cube.cubies[faces_centers[animation_face]].shape_orientation = multiply_quaternions(rotation, r_cube.cubies[faces_centers[animation_face]].shape_orientation);
		if(animation_frame == 10){
			if(!animation_direction){
				temp_shape = r_cube.cubies[faces_middles[animation_face][3]];
				for(i = 3; i > 0; i--){
					r_cube.cubies[faces_middles[animation_face][i]] = r_cube.cubies[faces_middles[animation_face][i - 1]];
				}
				r_cube.cubies[faces_middles[animation_face][0]] = temp_shape;

				temp_shape = r_cube.cubies[faces_corners[animation_face][3]];
				for(i = 3; i > 0; i--){
					r_cube.cubies[faces_corners[animation_face][i]] = r_cube.cubies[faces_corners[animation_face][i - 1]];
				}
				r_cube.cubies[faces_corners[animation_face][0]] = temp_shape;
			} else {
				temp_shape = r_cube.cubies[faces_middles[animation_face][0]];
				for(i = 0; i < 3; i++){
					r_cube.cubies[faces_middles[animation_face][i]] = r_cube.cubies[faces_middles[animation_face][i + 1]];
				}
				r_cube.cubies[faces_middles[animation_face][3]] = temp_shape;

				temp_shape = r_cube.cubies[faces_corners[animation_face][0]];
				for(i = 0; i < 3; i++){
					r_cube.cubies[faces_corners[animation_face][i]] = r_cube.cubies[faces_corners[animation_face][i + 1]];
				}
				r_cube.cubies[faces_corners[animation_face][3]] = temp_shape;
			}
		}
	}
}

void start_reorientation(){
	double best_score;
	double score;
	unsigned int i;
	unsigned int j;
	orientation check_orientation;

	original_orientation = current_orientation;
	reorient_orientation = (orientation) {.real = 1, .i = 0, .j = 0, .k = 0};
	best_score = orientation_score(original_orientation, reorient_orientation);

	for(i = 0; i < 3; i++){
		for(j = 1; j < 4; j++){
			check_orientation = create_orientation(face_vectors[i*2], j*M_PI/2);
			score = orientation_score(original_orientation, check_orientation);
			if(score < best_score){
				best_score = score;
				reorient_orientation = check_orientation;
			}
		}
	}

	for(i = 0; i < 4; i++){
		for(j = 1; j < 3; j++){
			check_orientation = create_orientation(corner_vectors[i], j*2*M_PI/3);
			score = orientation_score(original_orientation, check_orientation);
			if(score < best_score){
				best_score = score;
				reorient_orientation = check_orientation;
			}
		}
	}

	for(i = 0; i < 6; i++){
		check_orientation = create_orientation(edge_vectors[i], M_PI);
		score = orientation_score(original_orientation, check_orientation);
		if(score < best_score){
			best_score = score;
			reorient_orientation = check_orientation;
		}
	}

	reorient_frame = 0;
}

void do_reorient_frame(){
	orientation next_rotation;
	orientation total_rotation;
	vec3 vec;
	double total_angle;

	if(reorient_frame < ORIENT_FRAMES){
		reorient_frame++;
		total_rotation = multiply_quaternions(reorient_orientation, inverse_quaternion(original_orientation));
		vec = (vec3) {.x = total_rotation.i, .y = total_rotation.j, .z = total_rotation.k};
		total_angle = 2*acos(total_rotation.real);
		if(total_angle > M_PI)
			total_angle = total_angle - 2*M_PI;
		next_rotation = create_orientation(vec, total_angle/ORIENT_FRAMES);
		current_orientation = multiply_quaternions(next_rotation, current_orientation);
		rotate_cube(next_rotation);
	}
}

unsigned char check_r_cube(){
	unsigned int i;

	for(i = 0; i < 26; i++){
		if(!r_cube.cubies[i].triangles)
			return 1;
	}

	return 0;
}

void free_r_cube(){
	unsigned int i;

	for(i = 0; i < 26; i++){
		free(r_cube.cubies[i].triangles);
	}
}

void create_r_cube(){
	//Top slice
	create_cube(r_cube.cubies, (vec3) {.x = 0, .y = 0, .z = 5.5}, 1, COLOR_BLACK, COLOR_RED, COLOR_BLUE, COLOR_BLACK, COLOR_YELLOW, COLOR_BLACK);
	translate_shape(r_cube.cubies, (vec3) {.x = -1.1, .y = -1.1, .z = -1.1});
	create_cube(r_cube.cubies + 1, (vec3) {.x = 0, .y = 0, .z = 5.5}, 1, COLOR_BLACK, COLOR_RED, COLOR_BLACK, COLOR_BLACK, COLOR_YELLOW, COLOR_BLACK);
	translate_shape(r_cube.cubies + 1, (vec3) {.x = 0, .y = -1.1, .z = -1.1});
	create_cube(r_cube.cubies + 2, (vec3) {.x = 0, .y = 0, .z = 5.5}, 1, COLOR_BLACK, COLOR_RED, COLOR_BLACK, COLOR_GREEN, COLOR_YELLOW, COLOR_BLACK);
	translate_shape(r_cube.cubies + 2, (vec3) {.x = 1.1, .y = -1.1, .z = -1.1});
	create_cube(r_cube.cubies + 3, (vec3) {.x = 0, .y = 0, .z = 5.5}, 1, COLOR_BLACK, COLOR_RED, COLOR_BLUE, COLOR_BLACK, COLOR_BLACK, COLOR_BLACK);
	translate_shape(r_cube.cubies + 3, (vec3) {.x = -1.1, .y = -1.1, .z = 0});
	create_cube(r_cube.cubies + 4, (vec3) {.x = 0, .y = 0, .z = 5.5}, 1, COLOR_BLACK, COLOR_RED, COLOR_BLACK, COLOR_BLACK, COLOR_BLACK, COLOR_BLACK);
	translate_shape(r_cube.cubies + 4, (vec3) {.x = 0, .y = -1.1, .z = 0});
	create_cube(r_cube.cubies + 5, (vec3) {.x = 0, .y = 0, .z = 5.5}, 1, COLOR_BLACK, COLOR_RED, COLOR_BLACK, COLOR_GREEN, COLOR_BLACK, COLOR_BLACK);
	translate_shape(r_cube.cubies + 5, (vec3) {.x = 1.1, .y = -1.1, .z = 0});
	create_cube(r_cube.cubies + 6, (vec3) {.x = 0, .y = 0, .z = 5.5}, 1, COLOR_BLACK, COLOR_RED, COLOR_BLUE, COLOR_BLACK, COLOR_BLACK, COLOR_CYAN);
	translate_shape(r_cube.cubies + 6, (vec3) {.x = -1.1, .y = -1.1, .z = 1.1});
	create_cube(r_cube.cubies + 7, (vec3) {.x = 0, .y = 0, .z = 5.5}, 1, COLOR_BLACK, COLOR_RED, COLOR_BLACK, COLOR_BLACK, COLOR_BLACK, COLOR_CYAN);
	translate_shape(r_cube.cubies + 7, (vec3) {.x = 0, .y = -1.1, .z = 1.1});
	create_cube(r_cube.cubies + 8, (vec3) {.x = 0, .y = 0, .z = 5.5}, 1, COLOR_BLACK, COLOR_RED, COLOR_BLACK, COLOR_GREEN, COLOR_BLACK, COLOR_CYAN);
	translate_shape(r_cube.cubies + 8, (vec3) {.x = 1.1, .y = -1.1, .z = 1.1});

	//Middle slice
	create_cube(r_cube.cubies + 9, (vec3) {.x = 0, .y = 0, .z = 5.5}, 1, COLOR_BLACK, COLOR_BLACK, COLOR_BLUE, COLOR_BLACK, COLOR_YELLOW, COLOR_BLACK);
	translate_shape(r_cube.cubies + 9, (vec3) {.x = -1.1, .y = 0, .z = -1.1});
	create_cube(r_cube.cubies + 10, (vec3) {.x = 0, .y = 0, .z = 5.5}, 1, COLOR_BLACK, COLOR_BLACK, COLOR_BLACK, COLOR_BLACK, COLOR_YELLOW, COLOR_BLACK);
	translate_shape(r_cube.cubies + 10, (vec3) {.x = 0, .y = 0, .z = -1.1});
	create_cube(r_cube.cubies + 11, (vec3) {.x = 0, .y = 0, .z = 5.5}, 1, COLOR_BLACK, COLOR_BLACK, COLOR_BLACK, COLOR_GREEN, COLOR_YELLOW, COLOR_BLACK);
	translate_shape(r_cube.cubies + 11, (vec3) {.x = 1.1, .y = 0, .z = -1.1});
	create_cube(r_cube.cubies + 12, (vec3) {.x = 0, .y = 0, .z = 5.5}, 1, COLOR_BLACK, COLOR_BLACK, COLOR_BLUE, COLOR_BLACK, COLOR_BLACK, COLOR_BLACK);
	translate_shape(r_cube.cubies + 12, (vec3) {.x = -1.1, .y = 0, .z = 0});
	create_cube(r_cube.cubies + 13, (vec3) {.x = 0, .y = 0, .z = 5.5}, 1, COLOR_BLACK, COLOR_BLACK, COLOR_BLACK, COLOR_GREEN, COLOR_BLACK, COLOR_BLACK);
	translate_shape(r_cube.cubies + 13, (vec3) {.x = 1.1, .y = 0, .z = 0});
	create_cube(r_cube.cubies + 14, (vec3) {.x = 0, .y = 0, .z = 5.5}, 1, COLOR_BLACK, COLOR_BLACK, COLOR_BLUE, COLOR_BLACK, COLOR_BLACK, COLOR_CYAN);
	translate_shape(r_cube.cubies + 14, (vec3) {.x = -1.1, .y = 0, .z = 1.1});
	create_cube(r_cube.cubies + 15, (vec3) {.x = 0, .y = 0, .z = 5.5}, 1, COLOR_BLACK, COLOR_BLACK, COLOR_BLACK, COLOR_BLACK, COLOR_BLACK, COLOR_CYAN);
	translate_shape(r_cube.cubies + 15, (vec3) {.x = 0, .y = 0, .z = 1.1});
	create_cube(r_cube.cubies + 16, (vec3) {.x = 0, .y = 0, .z = 5.5}, 1, COLOR_BLACK, COLOR_BLACK, COLOR_BLACK, COLOR_GREEN, COLOR_BLACK, COLOR_CYAN);
	translate_shape(r_cube.cubies + 16, (vec3) {.x = 1.1, .y = 0, .z = 1.1});

	//Bottom slice
	create_cube(r_cube.cubies + 17, (vec3) {.x = 0, .y = 0, .z = 5.5}, 1, COLOR_MAGENTA, COLOR_BLACK, COLOR_BLUE, COLOR_BLACK, COLOR_YELLOW, COLOR_BLACK);
	translate_shape(r_cube.cubies + 17, (vec3) {.x = -1.1, .y = 1.1, .z = -1.1});
	create_cube(r_cube.cubies + 18, (vec3) {.x = 0, .y = 0, .z = 5.5}, 1, COLOR_MAGENTA, COLOR_BLACK, COLOR_BLACK, COLOR_BLACK, COLOR_YELLOW, COLOR_BLACK);
	translate_shape(r_cube.cubies + 18, (vec3) {.x = 0, .y = 1.1, .z = -1.1});
	create_cube(r_cube.cubies + 19, (vec3) {.x = 0, .y = 0, .z = 5.5}, 1, COLOR_MAGENTA, COLOR_BLACK, COLOR_BLACK, COLOR_GREEN, COLOR_YELLOW, COLOR_BLACK);
	translate_shape(r_cube.cubies + 19, (vec3) {.x = 1.1, .y = 1.1, .z = -1.1});
	create_cube(r_cube.cubies + 20, (vec3) {.x = 0, .y = 0, .z = 5.5}, 1, COLOR_MAGENTA, COLOR_BLACK, COLOR_BLUE, COLOR_BLACK, COLOR_BLACK, COLOR_BLACK);
	translate_shape(r_cube.cubies + 20, (vec3) {.x = -1.1, .y = 1.1, .z = 0});
	create_cube(r_cube.cubies + 21, (vec3) {.x = 0, .y = 0, .z = 5.5}, 1, COLOR_MAGENTA, COLOR_BLACK, COLOR_BLACK, COLOR_BLACK, COLOR_BLACK, COLOR_BLACK);
	translate_shape(r_cube.cubies + 21, (vec3) {.x = 0, .y = 1.1, .z = 0});
	create_cube(r_cube.cubies + 22, (vec3) {.x = 0, .y = 0, .z = 5.5}, 1, COLOR_MAGENTA, COLOR_BLACK, COLOR_BLACK, COLOR_GREEN, COLOR_BLACK, COLOR_BLACK);
	translate_shape(r_cube.cubies + 22, (vec3) {.x = 1.1, .y = 1.1, .z = 0});
	create_cube(r_cube.cubies + 23, (vec3) {.x = 0, .y = 0, .z = 5.5}, 1, COLOR_MAGENTA, COLOR_BLACK, COLOR_BLUE, COLOR_BLACK, COLOR_BLACK, COLOR_CYAN);
	translate_shape(r_cube.cubies + 23, (vec3) {.x = -1.1, .y = 1.1, .z = 1.1});
	create_cube(r_cube.cubies + 24, (vec3) {.x = 0, .y = 0, .z = 5.5}, 1, COLOR_MAGENTA, COLOR_BLACK, COLOR_BLACK, COLOR_BLACK, COLOR_BLACK, COLOR_CYAN);
	translate_shape(r_cube.cubies + 24, (vec3) {.x = 0, .y = 1.1, .z = 1.1});
	create_cube(r_cube.cubies + 25, (vec3) {.x = 0, .y = 0, .z = 5.5}, 1, COLOR_MAGENTA, COLOR_BLACK, COLOR_BLACK, COLOR_GREEN, COLOR_BLACK, COLOR_CYAN);
	translate_shape(r_cube.cubies + 25, (vec3) {.x = 1.1, .y = 1.1, .z = 1.1});

	if(check_r_cube()){
		free_r_cube();
		free_z_buffer();
		CAM_screen_free(screen);
		notcurses_stop(nc);
		fprintf(stderr, "Error: not enough memory\n");
		exit(1);
	}
}

orientation create_random_rotation(){
	vec3 v;

	v = (vec3) {.x = rand()%100 - 50, .y = rand()%100 - 50, .z = rand()%100 - 50};

	return create_orientation(v, 0.005);
}

unsigned int get_random_seed(){
	struct timespec current_time;

	clock_gettime(CLOCK_MONOTONIC, &current_time);
	return current_time.tv_nsec%UINT_MAX;
}

unsigned int get_seed_from_string(char *string){
	unsigned int seed = 0;

	while(*string){
		seed = (seed<<7) | *string;
		string++;
	}

	return seed;
}

unsigned char write_shape(shape s, unsigned int max_triangles, FILE *fp){
	if(!fwrite(&(s.num_triangles), sizeof(unsigned int), 1, fp) || s.num_triangles > max_triangles){
		return 1;
	}
	if(fwrite(s.triangles, sizeof(triangle), s.num_triangles, fp) < s.num_triangles){
		return 1;
	}
	if(!fwrite(&(s.center), sizeof(vec3), 1, fp)){
		return 1;
	}
	if(!fwrite(&(s.shape_orientation), sizeof(orientation), 1, fp)){
		return 1;
	}

	return 0;
}

unsigned char read_shape(shape *s, unsigned int max_triangles, FILE *fp){
	if(!fread(&(s->num_triangles), sizeof(unsigned int), 1, fp) || s->num_triangles > max_triangles){
		return 1;
	}
	if(fread(s->triangles, sizeof(triangle), s->num_triangles, fp) < s->num_triangles){
		return 1;
	}
	if(!fread(&(s->center), sizeof(vec3), 1, fp)){
		return 1;
	}
	if(!fread(&(s->shape_orientation), sizeof(orientation), 1, fp)){
		return 1;
	}

	return 0;
}

unsigned char write_rubiks_cube(FILE *fp){
	unsigned char i;

	for(i = 0; i < 26; i++){
		if(write_shape(r_cube.cubies[i], 12, fp)){
			return 1;
		}
	}
	if(!fwrite(&current_orientation, sizeof(orientation), 1, fp)){
		return 1;
	}

	return 0;
}

unsigned char read_rubiks_cube(FILE *fp){
	unsigned char i;

	for(i = 0; i < 26; i++){
		if(read_shape(r_cube.cubies + i, 12, fp)){
			return 1;
		}
	}
	if(!fread(&current_orientation, sizeof(orientation), 1, fp)){
		return 1;
	}

	return 0;
}

//mkdir -p
static void make_dirs(char *path){
	char *p;

	for(p = path + 1; *p; p++){
		if(*p == '/' || *p == '\\'){
			char c = *p;

			*p = '\0';
			mkdir(path, 0755);
			*p = c;
		}
	}
	mkdir(path, 0755);
}

//Where a save named in the menu goes: a bare name lands in
//$XDG_DATA_HOME/twistty (~/.local/share/twistty; %APPDATA%\twistty on
//Windows), so saves do not end up in whatever folder the game was started
//from; a name with a slash (or on Windows a backslash or drive) is a path
static void save_path(const char *name, char *out, size_t size){
	const char *base = getenv("XDG_DATA_HOME");
	const char *home = getenv("HOME");
	char dir[4096];

#ifdef _WIN32
	const char *appdata = getenv("APPDATA");

	if(strchr(name, '/') || strchr(name, '\\') || strchr(name, ':')){
		snprintf(out, size, "%s", name);
		return;
	}
	if(appdata && *appdata){
		snprintf(dir, sizeof(dir), "%s\\twistty", appdata);
		make_dirs(dir);
		snprintf(out, size, "%s\\%s", dir, name);
		return;
	}
#endif
	if(strchr(name, '/')){
		snprintf(out, size, "%s", name);
		return;
	}
	if(base && *base){
		snprintf(dir, sizeof(dir), "%s/twistty", base);
	} else if(home && *home){
		snprintf(dir, sizeof(dir), "%s/.local/share/twistty", home);
	} else {
		snprintf(out, size, "%s", name);
		return;
	}
	make_dirs(dir);
	snprintf(out, size, "%s/%s", dir, name);
}

unsigned char open_menu(){
	menu main_menu;
	menu unable_menu;
	text_entry seed_entry;
	char *menu_items[5] = {"Resume", "Scramble", "Save", "Load", "Exit"};
	char *ok_item = "Ok";
	char input_buffer[32];
	char path[4200];
	unsigned int seed;
	FILE *fp;

	main_menu = create_menu("Options", menu_items, 5, 1, 2);

	do_menu(&main_menu);
	if(main_menu.cancelled){
		main_menu.current_choice = 0;
	}

	switch(main_menu.current_choice){
		case 0:
			free_menu(main_menu);
			break;
		case 1:
			free_menu(main_menu);
			seed_entry = create_text_entry("Enter Seed", 1, 2);
			do_text_entry(&seed_entry, input_buffer, 32);
			free_text_entry(seed_entry);
			if(seed_entry.cancelled){
				return 0;
			}
			if(input_buffer[0]){
				seed = get_seed_from_string(input_buffer);
			} else {
				seed = get_random_seed();
			}
			srand(seed);
			scramble_moves_left = 30;
			log_line("scramble seed %u (%s)", seed, input_buffer[0] ? "typed" : "random");
			break;
		case 2:
			free_menu(main_menu);
			if(animation_frame < 10 || scramble_moves_left){
				unable_menu = create_menu("Unable to save during animation", &ok_item, 1, 1, 2);
				do_menu(&unable_menu);
				free_menu(unable_menu);
				return 0;
			}
			seed_entry = create_text_entry("Enter save name", 1, 2);
			do_text_entry(&seed_entry, input_buffer, 32);
			free_text_entry(seed_entry);
			if(seed_entry.cancelled || !input_buffer[0]){
				return 0;
			}
			save_path(input_buffer, path, sizeof(path));
			fp = fopen(path, "wb");
			if(!fp){
				main_menu = create_menu("Error saving file", &ok_item, 1, 1, 2);
				do_menu(&main_menu);
				free_menu(main_menu);
				return 0;
			}
			if(write_rubiks_cube(fp)){
				fclose(fp);
				main_menu = create_menu("Error saving file", &ok_item, 1, 1, 2);
				do_menu(&main_menu);
				free_menu(main_menu);
				return 0;
			}
			fclose(fp);
			log_line("saved %s", path);
			return 0;
		case 3:
			free_menu(main_menu);
			if(animation_frame < 10 || scramble_moves_left){
				unable_menu = create_menu("Unable to load during animation", &ok_item, 1, 1, 2);
				do_menu(&unable_menu);
				free_menu(unable_menu);
				return 0;
			}
			seed_entry = create_text_entry("Enter load name", 1, 2);
			do_text_entry(&seed_entry, input_buffer, 32);
			free_text_entry(seed_entry);
			if(seed_entry.cancelled || !input_buffer[0]){
				return 0;
			}
			save_path(input_buffer, path, sizeof(path));
			fp = fopen(path, "rb");
			if(!fp){
				main_menu = create_menu("Error loading file", &ok_item, 1, 1, 2);
				do_menu(&main_menu);
				free_menu(main_menu);
				return 0;
			}
			if(read_rubiks_cube(fp)){
				fclose(fp);
				free_r_cube();
				create_r_cube();
				main_menu = create_menu("Error loading file", &ok_item, 1, 1, 2);
				do_menu(&main_menu);
				free_menu(main_menu);
				return 0;
			}
			fclose(fp);
			log_line("loaded %s", path);
			return 0;
		case 4:
			free_menu(main_menu);
			return 1;
	}

	return 0;
}

/*
 * Drawing through notcurses (Asciiverse port).
 *
 * The cube is still rasterised by CAM into a screen of 8x13 pixels per
 * terminal cell, with the same depth buffer as before. What changes is the
 * last step: the classic view hands each cell to CAM's ASCII matcher as the
 * original did, and the other views average those pixels down to what a
 * notcurses blitter takes (half blocks, quadrants, sextants, octants or real
 * pixels) in true colour.
 */

enum {
	VIEW_CLASSIC,
	VIEW_HALF,
	VIEW_QUADRANT,
	VIEW_SEXTANT,
	VIEW_OCTANT,
	VIEW_PIXEL,
	VIEW_COUNT
};

static const char *view_names[VIEW_COUNT] = {"classic", "half", "quadrant", "sextant", "octant", "pixel"};
static unsigned char view_available[VIEW_COUNT];
static int view = -1;

//What each of the eight colour numbers looks like. Curses had no orange or
//white to give, so the original drew those faces magenta and cyan; they are
//the real cube colours here. The background keeps the original's light grey.
static const uint8_t palette[8][3] = {
	[COLOR_BLACK] = {22, 22, 24},
	[COLOR_RED] = {196, 30, 58},
	[COLOR_GREEN] = {0, 158, 96},
	[COLOR_YELLOW] = {255, 213, 0},
	[COLOR_BLUE] = {0, 81, 186},
	[COLOR_MAGENTA] = {255, 88, 0},
	[COLOR_CYAN] = {244, 244, 244},
	[COLOR_WHITE] = {211, 215, 207}
};

static unsigned int cell_px_y;
static unsigned int cell_px_x;
static unsigned char *pixel_index;
static size_t pixel_index_size;
static uint32_t *rgba;
static size_t rgba_size;

static FILE *log_fp;
static struct timespec log_start;

static void log_line(const char *format, ...){
	struct timespec now;
	long ms;
	va_list args;

	if(!log_fp){
		return;
	}
	clock_gettime(CLOCK_MONOTONIC, &now);
	ms = (now.tv_sec - log_start.tv_sec)*1000 + (now.tv_nsec - log_start.tv_nsec)/1000000;
	fprintf(log_fp, "%6ld.%03ld ", ms/1000, ms%1000);
	va_start(args, format);
	vfprintf(log_fp, format, args);
	va_end(args);
	fputc('\n', log_fp);
	fflush(log_fp);
}

static void log_snapshot(void){
	log_line("snapshot view %s size %ux%u orientation (%.3f %.3f %.3f %.3f) turn %s face %u dir %u frame %u scramble_left %u reorient_frame %u",
		view_names[view], term_cols, term_rows,
		current_orientation.real, current_orientation.i, current_orientation.j, current_orientation.k,
		animation_frame < 10 ? "yes" : "no", animation_face, animation_direction, animation_frame,
		scramble_moves_left, reorient_frame);
}

//Cells a blitter covers per terminal cell, in pixels across and down
static void view_geometry(int v, unsigned int *across, unsigned int *down, ncblitter_e *blitter){
	switch(v){
		case VIEW_HALF:
			*across = 1;
			*down = 2;
			*blitter = NCBLIT_2x1;
			break;
		case VIEW_QUADRANT:
			*across = 2;
			*down = 2;
			*blitter = NCBLIT_2x2;
			break;
		case VIEW_SEXTANT:
			*across = 2;
			*down = 3;
			*blitter = NCBLIT_3x2;
			break;
		case VIEW_OCTANT:
			*across = 2;
			*down = 4;
			*blitter = NCBLIT_4x2;
			break;
		case VIEW_PIXEL:
			*across = cell_px_x;
			*down = cell_px_y;
			*blitter = NCBLIT_PIXEL;
			break;
		default:
			*across = 1;
			*down = 1;
			*blitter = NCBLIT_1x1;
	}
}

static void create_cube_plane(void){
	ncplane_options opts;

	if(cube_plane){
		ncplane_destroy(cube_plane);
	}
	memset(&opts, 0, sizeof(opts));
	opts.rows = term_rows;
	opts.cols = term_cols;
	opts.name = "cube";
	cube_plane = ncplane_create(notcurses_stdplane(nc), &opts);
}

//(Re)build everything that depends on the terminal's size: CAM's screen, the
//depth buffer, the projection and the plane drawn into
static void setup_screen(void){
	unsigned int cdy = 0;
	unsigned int cdx = 0;

	notcurses_term_dim_yx(nc, &term_rows, &term_cols);
	if(term_rows < 1){
		term_rows = 1;
	}
	if(term_cols < 1){
		term_cols = 1;
	}
	ncplane_pixel_geom(notcurses_stdplane(nc), NULL, NULL, &cdy, &cdx, NULL, NULL);
	if(!cdy || !cdx || cdy*10 < cdx*15 || cdy*10 > cdx*28){
		//The terminal did not say, or said something no font is (tmux
		//gives a pane the whole window's pixels, so a split pane looks
		//like square or very tall cells): cells are about twice as tall
		//as wide
		log_line("cell %ux%u px not believed, using 10x20", cdx, cdy);
		cdy = 20;
		cdx = 10;
	}
	cell_px_y = cdy;
	cell_px_x = cdx;

	free_z_buffer();
	if(screen){
		CAM_screen_free(screen);
	}
	screen = CAM_screen_create(NULL, term_cols, term_rows);
	if(!screen){
		notcurses_stop(nc);
		fprintf(stderr, "Error: not enough memory\n");
		exit(1);
	}
	//A pixel of CAM's screen is cdx/8 wide and cdy/13 tall
	y_scale = (cdx/8.0)/(cdy/13.0);
	if(screen->width > screen->height/y_scale){
		fov_constant = screen->height/y_scale*4/5;
	} else {
		fov_constant = screen->width*4/5;
	}
	if(create_z_buffer()){
		notcurses_stop(nc);
		fprintf(stderr, "Error: not enough memory\n");
		exit(1);
	}
	create_cube_plane();
	log_line("screen %ux%u cells, cell %ux%u px, CAM %ux%u px, y_scale %.3f", term_cols, term_rows, cdx, cdy, screen->width, screen->height, y_scale);
}

static void put_cell(void *parent, unsigned int char_x, unsigned int char_y, char c, unsigned char foreground, unsigned char background){
	(void) parent;
	ncplane_set_fg_rgb8(cube_plane, palette[foreground][0], palette[foreground][1], palette[foreground][2]);
	ncplane_set_bg_rgb8(cube_plane, palette[background][0], palette[background][1], palette[background][2]);
	ncplane_putchar_yx(cube_plane, char_y, char_x, c);
}

static int grow(void **buffer, size_t *size, size_t needed){
	void *bigger;

	if(*size >= needed){
		return 0;
	}
	bigger = realloc(*buffer, needed);
	if(!bigger){
		return 1;
	}
	*buffer = bigger;
	*size = needed;

	return 0;
}

//Average CAM's pixels down (or up, for real pixels) to the blitter's grid and
//hand the picture to notcurses
static int blit_view(void){
	unsigned int across;
	unsigned int down;
	unsigned int out_w;
	unsigned int out_h;
	unsigned int x;
	unsigned int y;
	unsigned int ox;
	unsigned int oy;
	unsigned int x0;
	unsigned int x1;
	unsigned int y0;
	unsigned int y1;
	unsigned int r;
	unsigned int g;
	unsigned int b;
	unsigned int n;
	unsigned int w;
	unsigned int h;
	const uint8_t *col;
	ncblitter_e blitter;
	struct ncvisual *visual;
	struct ncvisual_options vopts;

	view_geometry(view, &across, &down, &blitter);
	w = screen->width;
	h = screen->height;
	out_w = term_cols*across;
	out_h = term_rows*down;
	if(grow((void **) &pixel_index, &pixel_index_size, (size_t) w*h) || grow((void **) &rgba, &rgba_size, (size_t) out_w*out_h*4)){
		return -1;
	}
	for(y = 0; y < h; y++){
		for(x = 0; x < w; x++){
			pixel_index[(size_t) y*w + x] = CAM_get_pix(screen, x, y);
		}
	}
	for(oy = 0; oy < out_h; oy++){
		y0 = (unsigned long) oy*h/out_h;
		y1 = (unsigned long) (oy + 1)*h/out_h;
		if(y1 <= y0){
			y1 = y0 + 1;
		}
		for(ox = 0; ox < out_w; ox++){
			x0 = (unsigned long) ox*w/out_w;
			x1 = (unsigned long) (ox + 1)*w/out_w;
			if(x1 <= x0){
				x1 = x0 + 1;
			}
			r = g = b = n = 0;
			for(y = y0; y < y1; y++){
				for(x = x0; x < x1; x++){
					col = palette[pixel_index[(size_t) y*w + x]];
					r += col[0];
					g += col[1];
					b += col[2];
					n++;
				}
			}
			//RGBA in memory order, whatever the byte order of uint32_t
			((uint8_t *) rgba)[((size_t) oy*out_w + ox)*4 + 0] = r/n;
			((uint8_t *) rgba)[((size_t) oy*out_w + ox)*4 + 1] = g/n;
			((uint8_t *) rgba)[((size_t) oy*out_w + ox)*4 + 2] = b/n;
			((uint8_t *) rgba)[((size_t) oy*out_w + ox)*4 + 3] = 255;
		}
	}
	visual = ncvisual_from_rgba(rgba, out_h, out_w*4, out_w);
	if(!visual){
		return -1;
	}
	memset(&vopts, 0, sizeof(vopts));
	vopts.n = cube_plane;
	vopts.scaling = NCSCALE_NONE;
	vopts.blitter = blitter;
	vopts.flags = NCVISUAL_OPTION_NODEGRADE;
	if(!ncvisual_blit(nc, visual, &vopts)){
		ncvisual_destroy(visual);
		return -1;
	}
	ncvisual_destroy(visual);

	return 0;
}

static void set_view(int v){
	if(v == view){
		return;
	}
	log_line("view %s -> %s", view >= 0 ? view_names[view] : "none", view_names[v]);
	view = v;
	create_cube_plane();
}

static void next_view(void){
	int v = view;

	do {
		v = (v + 1)%VIEW_COUNT;
	} while(!view_available[v]);
	set_view(v);
}

static void draw_frame(void){
	clear_z_buffer();
	CAM_fill(screen, COLOR_WHITE);
	render_cube();
	if(view == VIEW_CLASSIC){
		CAM_update(screen, put_cell);
	} else if(blit_view()){
		log_line("blit failed for %ux%u", term_cols, term_rows);
		//This terminal turned the view down after all: fall back a step
		log_line("view %s failed to draw", view_names[view]);
		view_available[view] = 0;
		next_view();
		CAM_dirty_screen(screen);
		if(view == VIEW_CLASSIC){
			CAM_update(screen, put_cell);
		} else {
			blit_view();
		}
	}
	if(notcurses_render(nc)){
		log_line("render failed");
	}
}

static int parse_view(const char *name){
	int v;

	for(v = 0; v < VIEW_COUNT; v++){
		if(!strcmp(name, view_names[v])){
			return v;
		}
	}

	return -1;
}

static const char *help_text =
	"twistty [--view NAME]\n"
	"\n"
	"Twistty: Benjamin Jones' cube that runs in your terminal, in true colour.\n"
	"\n"
	"  Arrows        turn the whole cube (Left/Right about the vertical axis,\n"
	"                Up/Down about the horizontal)\n"
	"  z Z           roll the cube\n"
	"  f b l r u d   turn a face counterclockwise (front, back, left, right,\n"
	"                up, down, as the cube is facing you now)\n"
	"  F B L R U D   turn it clockwise\n"
	"  Space         line the cube up square to the view\n"
	"  v             next view: classic (ASCII), half, quadrant, sextant,\n"
	"                octant, pixel; only those this terminal can show\n"
	"  m or Esc      menu: scramble (with an optional seed), save, load, exit\n"
	"\n"
	"  --view NAME   start in this view (classic, half, quadrant, sextant,\n"
	"                octant or pixel)\n"
	"\n"
	"Logging: TWISTTY_LOG=1 twistty 2>twistty.log\n";

int main(int argc, char **argv){
	orientation x_rotate;
	orientation y_rotate;
	orientation z_rotate;
	struct timespec current_time;
	struct timespec sleep_time;
	struct timespec last_snapshot;
	unsigned long int last_nanoseconds;
	unsigned long int current_nanoseconds;
	unsigned long int sleep_nanoseconds;
	unsigned char do_update;
	unsigned char quit = 0;
	unsigned char first_frame = 1;
	uint32_t key;
	ncinput ni;
	notcurses_options opts;
	int requested_view = -1;
	int i;
	int v;
	const char *log_env;

	for(i = 1; i < argc; i++){
		if(!strcmp(argv[i], "--help") || !strcmp(argv[i], "-h")){
			fputs(help_text, stdout);
			return 0;
		} else if(!strcmp(argv[i], "--version") || !strcmp(argv[i], "-V")){
			printf("twistty %s\n", VERSION);
			return 0;
		} else if(!strcmp(argv[i], "--view") && i + 1 < argc){
			requested_view = parse_view(argv[++i]);
			if(requested_view < 0){
				fprintf(stderr, "--view takes classic, half, quadrant, sextant, octant or pixel\n");
				return 2;
			}
		} else {
			fprintf(stderr, "unknown option %s (see --help)\n", argv[i]);
			return 2;
		}
	}

	log_env = getenv("TWISTTY_LOG");
	if(log_env && *log_env && strcmp(log_env, "0")){
		log_fp = stderr;
		clock_gettime(CLOCK_MONOTONIC, &log_start);
	}

	animation_frame = 10;
	reorient_frame = ORIENT_FRAMES;
	memset(&r_cube, 0, sizeof(rubiks_cube));
	CAM_init();

	memset(&opts, 0, sizeof(opts));
	opts.loglevel = NCLOGLEVEL_SILENT;
	opts.flags = NCOPTION_SUPPRESS_BANNERS;
	nc = notcurses_core_init(&opts, NULL);
	if(!nc){
		fprintf(stderr, "Error: could not start notcurses on this terminal\n");
		return 1;
	}

	view_available[VIEW_CLASSIC] = 1;
	view_available[VIEW_HALF] = notcurses_canhalfblock(nc);
	view_available[VIEW_QUADRANT] = notcurses_canquadrant(nc);
	view_available[VIEW_SEXTANT] = notcurses_cansextant(nc);
	view_available[VIEW_OCTANT] = notcurses_canoctant(nc);
	//tmux and screen claim sixel graphics whatever the terminal around them
	//can show, so real pixels are only offered outside them
	view_available[VIEW_PIXEL] = notcurses_canpixel(nc) && !getenv("TMUX") && !getenv("STY");
	log_line("start version %s truecolor %d views classic 1 half %d quadrant %d sextant %d octant %d pixel %d",
		VERSION, notcurses_cantruecolor(nc), view_available[VIEW_HALF], view_available[VIEW_QUADRANT],
		view_available[VIEW_SEXTANT], view_available[VIEW_OCTANT], view_available[VIEW_PIXEL]);

	if(requested_view >= 0 && view_available[requested_view]){
		view = requested_view;
	} else {
		//The finest blitter made of characters; real pixels only when asked for
		view = VIEW_CLASSIC;
		for(v = VIEW_HALF; v <= VIEW_OCTANT; v++){
			if(view_available[v]){
				view = v;
			}
		}
	}

	setup_screen();
	create_r_cube();

	x_rotate = create_orientation((vec3) {.x = 1, .y = 0, .z = 0}, M_PI/16);
	y_rotate = create_orientation((vec3) {.x = 0, .y = 1, .z = 0}, M_PI/16);
	z_rotate = create_orientation((vec3) {.x = 0, .y = 0, .z = 1}, M_PI/16);

	clock_gettime(CLOCK_MONOTONIC, &current_time);
	last_snapshot = current_time;
	last_nanoseconds = current_time.tv_sec*1000000000 + current_time.tv_nsec;
	while(!quit){
		if(!first_frame){
			do_update = 0;
		} else {
			do_update = 1;
			first_frame = 0;
		}
		key = menu_get_key(&ni, 0);
		if(key && key != (uint32_t) -1){
			log_line("input id 0x%x utf8 \"%s\" type %d mods 0x%x at %d,%d", key, ni.utf8, ni.evtype, ni.modifiers, ni.x, ni.y);
			//Shifted letters arrive as the letter plus a modifier under
			//the kitty keyboard protocol
			if(key < 128 && ni.utf8[0] && !ni.utf8[1]){
				key = (unsigned char) ni.utf8[0];
			}
			if(key >= 'a' && key <= 'z' && ncinput_shift_p(&ni)){
				key = key - 'a' + 'A';
			}
		}
		switch(key){
			case NCKEY_RESIZE:
				//Bring notcurses' idea of the screen up to date first
				notcurses_refresh(nc, NULL, NULL);
				setup_screen();
				do_update = 1;
				break;
			case NCKEY_UP:
				if(reorient_frame >= ORIENT_FRAMES){
					rotate_cube(x_rotate);
					current_orientation = multiply_quaternions(x_rotate, current_orientation);
					do_update = 1;
				}
				break;
			case NCKEY_DOWN:
				if(reorient_frame >= ORIENT_FRAMES){
					rotate_cube(inverse_quaternion(x_rotate));
					current_orientation = multiply_quaternions(inverse_quaternion(x_rotate), current_orientation);
					do_update = 1;
				}
				break;
			case NCKEY_LEFT:
				if(reorient_frame >= ORIENT_FRAMES){
					rotate_cube(inverse_quaternion(y_rotate));
					current_orientation = multiply_quaternions(inverse_quaternion(y_rotate), current_orientation);
					do_update = 1;
				}
				break;
			case NCKEY_RIGHT:
				if(reorient_frame >= ORIENT_FRAMES){
					rotate_cube(y_rotate);
					current_orientation = multiply_quaternions(y_rotate, current_orientation);
					do_update = 1;
				}
				break;
			case 'z':
				rotate_cube(z_rotate);
				current_orientation = multiply_quaternions(z_rotate, current_orientation);
				do_update = 1;
				break;
			case 'Z':
				rotate_cube(inverse_quaternion(z_rotate));
				current_orientation = multiply_quaternions(inverse_quaternion(z_rotate), current_orientation);
				do_update = 1;
				break;
			case ' ':
				if(reorient_frame >= ORIENT_FRAMES){
					log_line("reorient");
					start_reorientation();
				}
				break;
			case 'v':
				next_view();
				do_update = 1;
				break;
			case 'm':
			case NCKEY_ESC:
				log_line("menu open");
				quit = open_menu();
				log_line("menu closed%s", quit ? ", exit" : "");
				do_update = 1;
				clock_gettime(CLOCK_MONOTONIC, &current_time);
				last_nanoseconds = current_time.tv_sec*1000000000 + current_time.tv_nsec;
				break;
		}
		if(scramble_moves_left){
			if(animation_frame == 10){
				animation_frame = 0;
				animation_face = (animation_face + rand()%5 + 1)%6;
				animation_direction = rand()&1;
				scramble_moves_left--;
				log_line("scramble turn face %u dir %u, %u left", animation_face, animation_direction, scramble_moves_left);
			}
		} else if(key && key < 128 && strchr("fFuUdDlLrRbB", (int) key)){
			if(animation_frame >= 10){
				vec3 toward;

				switch(key){
					case 'f':
					case 'F':
						toward = (vec3) {.x = 0, .y = 0, .z = 1};
						break;
					case 'u':
					case 'U':
						toward = (vec3) {.x = 0, .y = 1, .z = 0};
						break;
					case 'd':
					case 'D':
						toward = (vec3) {.x = 0, .y = -1, .z = 0};
						break;
					case 'l':
					case 'L':
						toward = (vec3) {.x = 1, .y = 0, .z = 0};
						break;
					case 'r':
					case 'R':
						toward = (vec3) {.x = -1, .y = 0, .z = 0};
						break;
					default:
						toward = (vec3) {.x = 0, .y = 0, .z = -1};
				}
				animation_face = get_face(current_orientation, toward);
				animation_frame = 0;
				animation_direction = key >= 'A' && key <= 'Z';
				log_line("turn %c face %u dir %u", (char) key, animation_face, animation_direction);
			}
		}
		if(animation_frame < 10 || reorient_frame < ORIENT_FRAMES){
			do_update = 1;
		}
		do_animation_frame(current_orientation);
		do_reorient_frame();
		if(do_update){
			draw_frame();
		}

		clock_gettime(CLOCK_MONOTONIC, &current_time);
		if((current_time.tv_sec - last_snapshot.tv_sec)*1000 + (current_time.tv_nsec - last_snapshot.tv_nsec)/1000000 >= 500){
			last_snapshot = current_time;
			log_snapshot();
		}
		current_nanoseconds = current_time.tv_sec*1000000000 + current_time.tv_nsec;
		if(current_nanoseconds - last_nanoseconds < 50000000){
			sleep_nanoseconds = 50000000 + last_nanoseconds - current_nanoseconds;
			sleep_time.tv_sec = sleep_nanoseconds/1000000000;
			sleep_time.tv_nsec = sleep_nanoseconds - sleep_time.tv_sec*1000000000;
			nanosleep(&sleep_time, NULL);
		}
		last_nanoseconds += 50000000;
	}

	log_line("quit");
	notcurses_stop(nc);
	CAM_screen_free(screen);
	free_z_buffer();
	free_r_cube();
	free(pixel_index);
	free(rgba);

	return 0;
}
