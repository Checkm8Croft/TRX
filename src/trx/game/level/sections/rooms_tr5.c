#include <trx/core/benchmark.h>
#include <trx/core/file.h>
#include <trx/core/log.h>
#include <trx/core/utils.h>
#include <trx/game/const.h>
#include <trx/game/effects.h>
#include <trx/game/game_buf.h>
#include <trx/game/inject.h>
#include <trx/game/level/format/format.h>
#include <trx/game/level/sections/read.h>
#include <trx/game/rooms.h>

#include <string.h>

// Size of the fixed room header that follows the XELA marker and the block
// size. All offsets in the header are relative to its end.
#define M_HEADER_SIZE 208
#define M_ROOMLET_SIZE 56
#define M_LIGHT_SIZE 88
#define M_FOG_BULB_LIGHT 0xCD
#define M_FULL_INTENSITY 8191

typedef struct {
    int32_t x;
    int32_t z;
    int32_t y_bottom;
    int32_t y_top;
    uint16_t size_z;
    uint16_t size_x;
    uint32_t color;
    uint16_t num_lights;
    uint16_t num_statics;
    uint8_t reverb;
    uint8_t alternate_group;
    uint16_t water_scheme;
    int16_t flipped_room;
    uint16_t flags;
    uint32_t light_offset;
    uint32_t num_roomlets;
    uint32_t roomlet_offset;
    uint32_t vertex_offset;
    uint32_t face_offset;
    uint32_t sector_offset;
    uint32_t portal_end_offset;
} M_HEADER;

typedef struct {
    uint16_t num_vertices;
    uint16_t num_quads;
    uint16_t num_triangles;
} M_ROOMLET;

static float M_ReadFloat(TRX_FILE *const file)
{
    float value = 0.0f;
    File_ReadData(file, &value, sizeof(float));
    return value;
}

static void M_ReadHeader(
    M_HEADER *const header, const size_t start, TRX_FILE *const file)
{
    File_Seek(file, start + 4, FILE_SEEK_SET);
    File_Skip(file, 4); // sector end offset
    header->sector_offset = File_ReadU32(file);
    File_Skip(file, 4);
    header->portal_end_offset = File_ReadU32(file);
    header->x = File_ReadS32(file);
    File_Skip(file, 4);
    header->z = File_ReadS32(file);
    header->y_bottom = File_ReadS32(file);
    header->y_top = File_ReadS32(file);
    header->size_z = File_ReadU16(file);
    header->size_x = File_ReadU16(file);
    header->color = File_ReadU32(file);
    header->num_lights = File_ReadU16(file);
    header->num_statics = File_ReadU16(file);
    header->reverb = File_ReadU8(file);
    header->alternate_group = File_ReadU8(file);
    header->water_scheme = File_ReadU16(file);

    File_Seek(file, start + 76, FILE_SEEK_SET);
    header->flipped_room = File_ReadS16(file);
    header->flags = File_ReadU16(file);

    File_Seek(file, start + 144, FILE_SEEK_SET);
    header->light_offset = File_ReadU32(file);

    File_Seek(file, start + 168, FILE_SEEK_SET);
    header->num_roomlets = File_ReadU32(file);
    header->roomlet_offset = File_ReadU32(file);
    header->vertex_offset = File_ReadU32(file);
    header->face_offset = File_ReadU32(file);
}

// Reads the lights. Fog bulbs and shadow lights are left out for now.
static void M_ReadLights(
    ROOM *const room, const int32_t count, const size_t start,
    TRX_FILE *const file)
{
    room->num_lights = 0;
    room->lights = count == 0
        ? nullptr
        : GameBuf_Alloc(sizeof(LIGHT) * count, GBUF_ROOM_LIGHTS);

    for (int32_t i = 0; i < count; i++) {
        File_Seek(file, start + i * M_LIGHT_SIZE, FILE_SEEK_SET);
        float values[14];
        File_ReadData(file, values, sizeof(float) * 3); // position
        File_ReadData(file, &values[3], sizeof(float) * 3); // color
        File_Skip(file, 4);
        // inner, outer, inner angle, outer angle, range, direction
        File_ReadData(file, &values[6], sizeof(float) * 8);
        File_Skip(file, sizeof(int32_t) * 6);
        const uint8_t type = File_ReadU8(file);
        if (type == M_FOG_BULB_LIGHT || type >= LIGHT_TYPE_SHADOW) {
            continue;
        }

        LIGHT *const light = &room->lights[room->num_lights++];
        light->layout = LIGHT_LAYOUT_TR4;
        light->type = (LIGHT_TYPE)type;
        light->pos.x = (int32_t)values[0];
        light->pos.y = (int32_t)values[1];
        light->pos.z = (int32_t)values[2];
        float color[3];
        for (int32_t j = 0; j < 3; j++) {
            color[j] = values[3 + j] * 255.0f;
            CLAMP(color[j], 0.0f, 255.0f);
        }
        light->color.r = (uint8_t)color[0];
        light->color.g = (uint8_t)color[1];
        light->color.b = (uint8_t)color[2];
        light->u.tr4.intensity = M_FULL_INTENSITY;
        light->u.tr4.inner_radius = values[6];
        light->u.tr4.outer_radius = values[7];
        light->u.tr4.length = values[10];
        light->u.tr4.cutoff = values[10];
        light->u.tr4.dir.x = values[11];
        light->u.tr4.dir.y = values[12];
        light->u.tr4.dir.z = values[13];
    }
}

static void M_ReadRoomletHeaders(
    M_ROOMLET *const roomlets, const int32_t count, const size_t start,
    TRX_FILE *const file)
{
    for (int32_t i = 0; i < count; i++) {
        File_Seek(file, start + i * M_ROOMLET_SIZE, FILE_SEEK_SET);
        roomlets[i].num_vertices = File_ReadU16(file);
        File_Skip(file, 4); // water and shore vertices
        roomlets[i].num_quads = File_ReadU16(file);
        roomlets[i].num_triangles = File_ReadU16(file);
    }
}

static void M_ReadVertices(
    ROOM *const room, const int32_t count, TRX_FILE *const file)
{
    for (int32_t i = 0; i < count; i++) {
        ROOM_VERTEX *const vertex = &room->mesh.vertices[i];
        vertex->pos.x = (int16_t)M_ReadFloat(file);
        vertex->pos.y = (int16_t)M_ReadFloat(file);
        vertex->pos.z = (int16_t)M_ReadFloat(file);
        File_Skip(file, sizeof(float) * 3); // normal
        const uint32_t color = File_ReadU32(file);
        vertex->color = (RGBA_8888) {
            .r = (color >> 16) & 0xFF,
            .g = (color >> 8) & 0xFF,
            .b = color & 0xFF,
            .a = 255,
        };
        vertex->light_base = 0;
        vertex->flags.disable_wibble = false;
        vertex->flags.move = false;
        vertex->flags.glow = false;
    }
}

static RESULT M_ReadFace(
    FACE *const face, const int32_t vertex_count, const int32_t base_vertex,
    const int32_t num_vertices, TRX_FILE *const file)
{
    face->vertex_count = vertex_count;
    for (int32_t i = 0; i < vertex_count; i++) {
        const int32_t vertex = base_vertex + File_ReadU16(file);
        FAIL_IF(
            vertex >= num_vertices, "face names vertex %d of the %d the room holds",
            vertex, num_vertices);
        face->vertices[i] = vertex;
        face->texture_zw[i].z = 1.0f;
        face->texture_zw[i].w = 1.0f;
    }
    const uint16_t texture_idx = File_ReadU16(file);
    face->texture_idx = texture_idx & 0x3FFF;
    face->double_sided = (texture_idx & 0x8000) != 0;
    face->effects = File_ReadU16(file) & 1;
    face->enable_reflections = false;
    face->ps1_semi_transparent = false;
    return OK;
}

// Roomlets are a rendering split of the OG engine; merge them into one mesh.
static RESULT M_ReadRoomMesh(
    ROOM *const room, const M_HEADER *const header, const size_t data_start,
    TRX_FILE *const file, const INJECTION_ROOM_META inj_data)
{
    FAIL_IF(header->num_roomlets > 1024, "too many roomlets");
    M_ROOMLET roomlets[1024];
    const int32_t num_roomlets = header->num_roomlets;
    M_ReadRoomletHeaders(
        roomlets, num_roomlets, data_start + header->roomlet_offset, file);

    int32_t num_vertices = 0;
    int32_t num_quads = 0;
    int32_t num_triangles = 0;
    for (int32_t i = 0; i < num_roomlets; i++) {
        num_vertices += roomlets[i].num_vertices;
        num_quads += roomlets[i].num_quads;
        num_triangles += roomlets[i].num_triangles;
    }
    FAIL_IF(num_vertices > INT16_MAX, "too many vertices: %d", num_vertices);

    room->mesh.num_vertices = num_vertices;
    room->mesh.vertices = GameBuf_Alloc(
        sizeof(ROOM_VERTEX) * (num_vertices + inj_data.num_vertices),
        GBUF_ROOM_MESH);
    if (num_vertices > 0) {
        File_Seek(file, data_start + header->vertex_offset, FILE_SEEK_SET);
        M_ReadVertices(room, num_vertices, file);
    }

    room->mesh.face4s.count = num_quads;
    room->mesh.face3s.count = num_triangles;
    room->mesh.all_faces.count = num_quads + inj_data.num_quads + num_triangles
        + inj_data.num_triangles;
    FACE *const faces = GameBuf_Alloc(
        sizeof(FACE) * room->mesh.all_faces.count, GBUF_ROOM_MESH);
    room->mesh.all_faces.data = faces;
    room->mesh.face4s.data = faces;
    room->mesh.face3s.data = faces + num_quads + inj_data.num_quads;
    for (int32_t i = 0; i < inj_data.num_quads; i++) {
        faces[num_quads + i].vertex_count = 4;
    }
    for (int32_t i = 0; i < inj_data.num_triangles; i++) {
        room->mesh.face3s.data[num_triangles + i].vertex_count = 3;
    }

    FACE *quad = room->mesh.face4s.data;
    FACE *triangle = room->mesh.face3s.data;
    int32_t base_vertex = 0;
    if (num_quads + num_triangles > 0) {
        File_Seek(file, data_start + header->face_offset, FILE_SEEK_SET);
    }
    for (int32_t i = 0; i < num_roomlets; i++) {
        for (int32_t j = 0; j < roomlets[i].num_quads; j++) {
            MUST(M_ReadFace(quad++, 4, base_vertex, num_vertices, file));
        }
        for (int32_t j = 0; j < roomlets[i].num_triangles; j++) {
            MUST(M_ReadFace(triangle++, 3, base_vertex, num_vertices, file));
        }
        base_vertex += roomlets[i].num_vertices;
    }

    room->mesh.sprites.count = 0;
    room->mesh.sprites.data = inj_data.num_static_2ds == 0
        ? nullptr
        : GameBuf_Alloc(
              sizeof(ROOM_SPRITE) * inj_data.num_static_2ds, GBUF_ROOM_MESH);
    return OK;
}

static void M_ReadStaticMeshes(
    ROOM *const room, const int32_t count, TRX_FILE *const file,
    const INJECTION_ROOM_META inj_data)
{
    room->num_static_meshes = count;
    const int32_t alloc_count = count + inj_data.num_static_3ds;
    room->static_meshes = alloc_count == 0
        ? nullptr
        : GameBuf_Alloc(
              sizeof(STATIC_MESH) * alloc_count, GBUF_ROOM_STATIC_MESHES);
    for (int32_t i = 0; i < count; i++) {
        STATIC_MESH *const mesh = &room->static_meshes[i];
        mesh->pos.x = File_ReadS32(file);
        mesh->pos.y = File_ReadS32(file);
        mesh->pos.z = File_ReadS32(file);
        mesh->rot.y = File_ReadS16(file);
        mesh->shade.value_1 = File_ReadU16(file);
        mesh->shade.value_2 = mesh->shade.value_1;
        File_Skip(file, sizeof(uint16_t));
        mesh->static_num = File_ReadU16(file);
        mesh->draw_num = -1;
    }
}

static RESULT M_ReadRoom(
    LEVEL_CONTEXT *const ctx, TRX_FILE *const file, const int32_t room_num,
    const int32_t num_rooms)
{
    char marker[4];
    File_ReadData(file, marker, sizeof(marker));
    FAIL_IF(memcmp(marker, "XELA", sizeof(marker)) != 0, "no room marker");
    const uint32_t size = File_ReadU32(file);
    const size_t start = File_Pos(file);
    const size_t data_start = start + M_HEADER_SIZE;

    M_HEADER header;
    M_ReadHeader(&header, start, file);

    ROOM *const room = Room_Get(room_num);
    const INJECTION_ROOM_META inj_data = Inject_GetRoomMeta(room_num);
    room->pos.x = header.x;
    room->pos.y = 0;
    room->pos.z = header.z;
    room->min_floor = header.y_bottom;
    room->max_ceiling = header.y_top;
    room->size.z = header.size_z;
    room->size.x = header.size_x;

    MUST(M_ReadRoomMesh(room, &header, data_start, file, inj_data));

    const int32_t sector_count = room->size.x * room->size.z;
    room->sectors = GameBuf_Alloc(
        sizeof(SECTOR) * (sector_count + inj_data.num_sectors),
        GBUF_ROOM_SECTORS);
    File_Seek(file, data_start + header.sector_offset, FILE_SEEK_SET);
    Level_Section_ReadRoomSectors(ctx, file, room, sector_count);
    Level_Section_ReadRoomPortals(
        file, room_num, num_rooms, File_ReadS16(file));

    File_Seek(file, data_start + header.portal_end_offset, FILE_SEEK_SET);
    M_ReadStaticMeshes(room, header.num_statics, file, inj_data);

    M_ReadLights(
        room, header.num_lights, data_start + header.light_offset, file);

    const uint8_t r = (header.color >> 16) & 0xFF;
    const uint8_t g = (header.color >> 8) & 0xFF;
    const uint8_t b = header.color & 0xFF;
    room->ambient = (int16_t)((r + g + b) / 3);
    room->ambient_rgb = (RGB_888) { r, g, b };
    room->light_mode = RLM_NORMAL;

    room->flipped_room = header.flipped_room;
    Level_Section_SetRoomFlags(room, header.flags);
    room->item_num = NO_ITEM;
    room->effect_num = NO_EFFECT;
    room->water_scheme = (uint8_t)header.water_scheme;
    room->reverb_info = header.reverb;
    room->alternate_group = header.alternate_group;

    File_Seek(file, start + size, FILE_SEEK_SET);
    return OK;
}

RESULT Level_Section_ReadRoomsTR5(
    LEVEL_CONTEXT *const ctx, TRX_FILE *const file)
{
    RESULT result = OK;
    BENCHMARK benchmark = Benchmark_Start();

    const int32_t num_rooms = File_ReadS32(file);
    LOG_INFO("rooms: %d", num_rooms);
    if (num_rooms < 0 || num_rooms > MAX_ROOMS) {
        result =
            FAIL("too many rooms: %d, at most %d fit", num_rooms, MAX_ROOMS);
        goto finish;
    }

    Room_InitialiseRooms(num_rooms);
    for (int32_t i = 0; i < num_rooms; i++) {
        result = M_ReadRoom(ctx, file, i, num_rooms);
        if (!IS_OK(result)) {
            result = Result_Prefix(result, "room %d", i);
            goto finish;
        }
    }

    Level_Section_FinaliseRooms(file, num_rooms);

finish:
    Benchmark_End(&benchmark, nullptr);
    return result;
}
