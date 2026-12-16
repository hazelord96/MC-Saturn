/*
** Jo Sega Saturn Engine
** Copyright (c) 2012-2026, Johannes Fetz (johannesfetz@gmail.com)
** All rights reserved.
**
** Redistribution and use in source and binary forms, with or without
** modification, are permitted provided that the following conditions are met:
**     * Redistributions of source code must retain the above copyright
**       notice, this list of conditions and the following disclaimer.
**     * Redistributions in binary form must reproduce the above copyright
**       notice, this list of conditions and the following disclaimer in the
**       documentation and/or other materials provided with the distribution.
**     * Neither the name of the Johannes Fetz nor the
**       names of its contributors may be used to endorse or promote products
**       derived from this software without specific prior written permission.
**
** THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS" AND
** ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED
** WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE
** DISCLAIMED. IN NO EVENT SHALL Johannes Fetz BE LIABLE FOR ANY
** DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES
** (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES;
** LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND
** ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
** (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS
** SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
**
** (C) SPEEDSOFT 2026
** WARNING: Artificial Intellegence (AI) was used in whole or in part to code this application.
** Coders discretion is advised. We are sorry for the inconvenience.
** AI in question: Google AI Mode, for debugging, additions, and code snippets.
*/

#include <jo/jo.h>

jo_camera           cam;
jo_vertice          cube_vertices[] = JO_3D_CUBE_VERTICES(8);
jo_vertice          cur_vertices[] = JO_3D_CUBE_VERTICES(4);
jo_3d_quad          cube_quads[6];
jo_3d_quad          cur_quads[6];
jo_vertice          plane_vertices[] = JO_3D_PLANE_VERTICES(104);
jo_3d_quad          plane;
#define SIZE_X 8
#define SIZE_Y 8
#define SIZE_Z 8
#define GRID_SIZE 8
#define CUBE_SPACING 16 // Matches JO_3D_CUBE_VERTICES(16)
static short rot_x = 20; // Slight tilt so you see top/sides right away!
static short rot_y = 30;
static unsigned char grid[SIZE_X][SIZE_Y][SIZE_Z];
static bool is_paused = false;
static unsigned char cur_x;
static unsigned char cur_y;
static unsigned char cur_z;
static unsigned char selected_block = 1; // 0=Erase, 1=Cobble, 2=Grass, 3=Brick, 4=Wood
static short cam_z = 140; // Default distance from camera
static char status_msg[32] = "                    ";
static const char *block_names[] = {
    "0:ERASE ",
    "1:COBBLE",
    "2:GRASS ",
    "3:BRICK ",
    "4:WOOD  "
};
void create_cube(void)
{
    int i;

    jo_3d_create_cube(cube_quads, cube_vertices);
    for (i = 0; i < 6; ++i)
    {
        jo_3d_set_texture(&cube_quads[i], 0);
        cube_quads[i].attribute.sort = (cube_quads[i].attribute.sort & ~JO_3D_SORT_MASK) | JO_3D_SORT_CENTER;
    }
}
void                create_cursor(void)
{
    int             i;

    jo_3d_create_cube(cur_quads, cur_vertices);
    for (i = 0; i < 6; ++i)
        jo_3d_set_texture(&cur_quads[i], 0);
}

void                create_plane(void)
{
    jo_3d_create_plane(&plane, plane_vertices);
    jo_3d_set_texture(&plane, 1);
}


void                draw_floor(void)
{
    jo_3d_push_matrix();
    {
        jo_3d_rotate_matrix_x(-65);
        jo_3d_draw(&plane);
    }
    jo_3d_pop_matrix();
}

void draw_cube(int x, int y, int z)
{
    unsigned char block = grid[x][y][z];
    if (block == 0)
        return;

    // 1. Skip completely buried cubes right away
    if (x > 0 && x < GRID_SIZE - 1 &&
        y > 0 && y < GRID_SIZE - 1 &&
        z > 0 && z < GRID_SIZE - 1)
    {
        if (grid[x + 1][y][z] != 0 && grid[x - 1][y][z] != 0 &&
            grid[x][y + 1][z] != 0 && grid[x][y - 1][z] != 0 &&
            grid[x][y][z + 1] != 0 && grid[x][y][z - 1] != 0)
        {
            return;
        }
    }

    // 2. Apply this block's texture to all 6 faces
    for (int i = 0; i < 6; ++i)
        jo_3d_set_texture(&cube_quads[i], block);

    jo_3d_push_matrix();
    {
        jo_3d_translate_matrix((x * CUBE_SPACING) - 56,
                               (y * CUBE_SPACING) - 56,
                               (z * CUBE_SPACING) - 56);

        // 3. Draw only visible faces
        if (z == GRID_SIZE - 1 || grid[x][y][z + 1] == 0)
            jo_3d_draw(&cube_quads[0]);

        if (x == 0 || grid[x - 1][y][z] == 0)
            jo_3d_draw(&cube_quads[1]);

        if (z == 0 || grid[x][y][z - 1] == 0)
            jo_3d_draw(&cube_quads[2]);

        if (x == GRID_SIZE - 1 || grid[x + 1][y][z] == 0)
            jo_3d_draw(&cube_quads[3]);

        if (y == 0 || grid[x][y - 1][z] == 0)
            jo_3d_draw(&cube_quads[4]);

        if (y == GRID_SIZE - 1 || grid[x][y + 1][z] == 0)
            jo_3d_draw(&cube_quads[5]);
    }
    jo_3d_pop_matrix();
}



void save_world(void)
{
    if (!jo_backup_mount(JoInternalMemoryBackup))
    {
        jo_sprintf(status_msg, "SAVE ERR: NO RAM    ");
        return;
    }

    // Saves the entire 512-byte grid[8][8][8] array
    if (jo_backup_save_file_contents(JoInternalMemoryBackup, "MCRAFT_SAVE", "WORLD 1", grid, sizeof(grid)))
        jo_sprintf(status_msg, "SAVED TO BACKUP RAM!");
    else
        jo_sprintf(status_msg, "SAVE FAILED!        ");

    jo_backup_unmount(JoInternalMemoryBackup);
}

void load_world(void)
{
    if (!jo_backup_mount(JoInternalMemoryBackup))
    {
        jo_sprintf(status_msg, "LOAD ERR: NO RAM    ");
        return;
    }

    if (!jo_backup_file_exists(JoInternalMemoryBackup, "MCRAFT_SAVE"))
    {
        jo_sprintf(status_msg, "NO SAVE FOUND!      ");
        jo_backup_unmount(JoInternalMemoryBackup);
        return;
    }

    unsigned char *loaded_data = (unsigned char *)jo_backup_load_file_contents(JoInternalMemoryBackup, "MCRAFT_SAVE", JO_NULL);
    if (loaded_data != JO_NULL)
    {
        jo_memcpy(grid, loaded_data, sizeof(grid));
        jo_free(loaded_data);
        jo_sprintf(status_msg, "LOADED FROM RAM!    ");
    }
    else
    {
        jo_sprintf(status_msg, "LOAD FAILED!        ");
    }

    jo_backup_unmount(JoInternalMemoryBackup);
}


void my_gamepad(void)
{
    if (!jo_is_pad1_available())
        return;

    if (jo_is_pad1_key_down(JO_KEY_START))
        is_paused = !is_paused;
	if (jo_is_pad1_key_down(JO_KEY_C))
        save_world();

    if (jo_is_pad1_key_down(JO_KEY_Z))
        load_world();
    if (is_paused)
    {
        if (jo_is_pad1_key_down(JO_KEY_LEFT) && cur_x > 0)
            cur_x -= 1;
        if (jo_is_pad1_key_down(JO_KEY_RIGHT) && cur_x < GRID_SIZE - 1)
            cur_x += 1;
        if (jo_is_pad1_key_down(JO_KEY_UP) && cur_z > 0)
            cur_z -= 1;
        if (jo_is_pad1_key_down(JO_KEY_DOWN) && cur_z < GRID_SIZE - 1)
            cur_z += 1;
        if (jo_is_pad1_key_down(JO_KEY_A) && cur_y > 0)
            cur_y -= 1;
        if (jo_is_pad1_key_down(JO_KEY_B) && cur_y < GRID_SIZE - 1)
            cur_y += 1;

        if (jo_is_pad1_key_down(JO_KEY_X))
        {
            cur_x = 0;
            cur_y = 0;
            cur_z = 0;
        }

        // Cycle backward (0 -> 4)
		if (jo_is_pad1_key_down(JO_KEY_L))
		{
			if (selected_block == 0)
				selected_block = 4;
			else
				selected_block--;
		}

		// Cycle forward (4 -> 0)
		if (jo_is_pad1_key_down(JO_KEY_R))
		{
			selected_block++;
			if (selected_block > 4)
				selected_block = 0;
		}

		// Place whatever is selected (including 0 to erase!)
		if (jo_is_pad1_key_down(JO_KEY_Y))
		{
			grid[cur_x][cur_y][cur_z] = selected_block;
		}

    }
    else
    {
        if (jo_is_pad1_key_pressed(JO_KEY_LEFT))
            rot_y -= 3;
        if (jo_is_pad1_key_pressed(JO_KEY_RIGHT))
            rot_y += 3;
        if (jo_is_pad1_key_pressed(JO_KEY_UP))
            rot_x -= 3;
        if (jo_is_pad1_key_pressed(JO_KEY_DOWN))
            rot_x += 3;

        // A = Zoom in (move chunk closer to camera)
        if (jo_is_pad1_key_pressed(JO_KEY_A) && cam_z > 70)
            cam_z -= 3;

        // B = Zoom out (move chunk farther from camera)
        if (jo_is_pad1_key_pressed(JO_KEY_B) && cam_z < 300)
            cam_z += 3;
    }

}

void draw_cur(void)
{
    jo_3d_push_matrix();
    {
        jo_3d_translate_matrix((cur_x * CUBE_SPACING) - 56,
                               (cur_y * CUBE_SPACING) - 56,
                               (cur_z * CUBE_SPACING) - 56);
        jo_3d_draw_array(cur_quads, 6);
    }
    jo_3d_pop_matrix();
}


void make_board(void)
{
	static unsigned char cx;
	static unsigned char cy;
	static unsigned char cz;
	for (cy = 6; cy < 8; cy++) {
		for (cz = 0; cz < 8; cz++) {
			for (cx = 0; cx < 8; cx++) {
				grid[cx][cy][cz] = 1;
			}
		}
	}
}
void draw_map(void)
{
	static unsigned char cx;
	static unsigned char cy;
	static unsigned char cz;
	for (cx = 0; cx < GRID_SIZE; cx++)
	{
		for (cy = 0; cy < GRID_SIZE; cy++)
		{
			for (cz = 0; cz < GRID_SIZE; cz++)
			{
				if (grid[cx][cy][cz] != 0)
				{
					draw_cube(cx, cy, cz);
				}
			}
		}
	}
}

void			    my_draw(void)
{
    jo_printf(0, 1, "MC SATURN - BUILD ANYTHING");
	if (is_paused)
	{
		jo_printf(12, 2, "EDIT [%s]", block_names[selected_block]);
	}
	else
	{
		jo_printf(12, 2, "VIEW             "); // Clears the text in View Mode
	}
	jo_3d_camera_look_at(&cam);

    //draw_floor();
    //draw_ghost();
    //draw_cube();
     jo_3d_push_matrix();
    {
        jo_3d_translate_matrix(0, 0, cam_z);
        jo_3d_rotate_matrix_x(rot_x);
        jo_3d_rotate_matrix_y(rot_y);
        draw_map();
        if (is_paused)
            draw_cur();
    }
    jo_3d_pop_matrix();

    jo_printf(0, 28, "Polygon count: %d  ", jo_3d_get_polygon_count());
    jo_printf(0, 27, "%s", status_msg);
}

void			jo_main(void)
{
	jo_core_init(JO_COLOR_DarkGray);

    jo_3d_camera_init(&cam);
	jo_sprite_add_tga(JO_ROOT_DIR, "CUR.TGA", JO_COLOR_Purple);      // Slot 0: Cursor
	jo_sprite_add_tga(JO_ROOT_DIR, "BOX.TGA", JO_COLOR_Transparent); // Slot 1: Cobble
	jo_sprite_add_tga(JO_ROOT_DIR, "GRS.TGA", JO_COLOR_Transparent); // Slot 2: Grass
	jo_sprite_add_tga(JO_ROOT_DIR, "BRK.TGA", JO_COLOR_Transparent); // Slot 3: Brick
	jo_sprite_add_tga(JO_ROOT_DIR, "WOD.TGA", JO_COLOR_Transparent); // Slot 4: Wood
	jo_set_background_tga(JO_ROOT_DIR, "BLISS.TGA", JO_COLOR_Transparent);
    //jo_sprite_add_tga(JO_ROOT_DIR, "FLR.TGA", JO_COLOR_Transparent);
    //jo_sprite_add_tga(JO_ROOT_DIR, "G.TGA", JO_COLOR_Green);
	make_board();
    create_cube();
    create_cursor();
    //create_ghost();
    //create_plane();
	jo_core_add_callback(my_gamepad);
	jo_core_add_callback(my_draw);
	jo_core_run();
}

/*
** END OF FILE
*/
