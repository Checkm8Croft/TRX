#pragma once

#include <trx/core/file.h>
#include <trx/core/result.h>
#include <trx/game/level/context.h>
#include <trx/game/rooms/types.h>

#define ANIM_BONE_SIZE 4

RESULT Level_Section_ReadPalettes(LEVEL_CONTEXT *ctx, TRX_FILE *file);
RESULT Level_Section_ReadTexturePages(LEVEL_CONTEXT *ctx, TRX_FILE *file);
RESULT Level_Section_ReadRooms(LEVEL_CONTEXT *ctx, TRX_FILE *file);
RESULT Level_Section_ReadRoomsTR5(LEVEL_CONTEXT *ctx, TRX_FILE *file);
void Level_Section_ReadRoomPortals(
    TRX_FILE *file, int32_t room_num, int32_t num_rooms, int32_t num_portals);
void Level_Section_ReadRoomSectors(
    LEVEL_CONTEXT *ctx, TRX_FILE *file, ROOM *room, int32_t sector_count);
void Level_Section_SetRoomFlags(ROOM *room, uint16_t flags);
void Level_Section_FinaliseRooms(TRX_FILE *file, int32_t num_rooms);
RESULT Level_Section_ReadObjectMeshes(LEVEL_CONTEXT *ctx, TRX_FILE *file);
RESULT Level_Section_ReadAnims(LEVEL_CONTEXT *ctx, TRX_FILE *file);
RESULT Level_Section_ReadAnimChanges(LEVEL_CONTEXT *ctx, TRX_FILE *file);
RESULT Level_Section_ReadAnimRanges(LEVEL_CONTEXT *ctx, TRX_FILE *file);
RESULT Level_Section_ReadAnimCommands(LEVEL_CONTEXT *ctx, TRX_FILE *file);
RESULT Level_Section_ReadAnimBones(LEVEL_CONTEXT *ctx, TRX_FILE *file);
RESULT Level_Section_ReadAnimFrames(LEVEL_CONTEXT *ctx, TRX_FILE *file);
RESULT Level_Section_ReadObjects(LEVEL_CONTEXT *ctx, TRX_FILE *file);
RESULT Level_Section_ReadStaticObjects(LEVEL_CONTEXT *ctx, TRX_FILE *file);
RESULT Level_Section_ReadObjectTextures(LEVEL_CONTEXT *ctx, TRX_FILE *file);
RESULT Level_Section_ReadSpriteTextures(LEVEL_CONTEXT *ctx, TRX_FILE *file);
RESULT Level_Section_ReadSpriteSequences(LEVEL_CONTEXT *ctx, TRX_FILE *file);
RESULT Level_Section_ReadPathingData(LEVEL_CONTEXT *ctx, TRX_FILE *file);
RESULT Level_Section_ReadAnimatedTextureRanges(
    LEVEL_CONTEXT *ctx, TRX_FILE *file);
RESULT Level_Section_ReadLightMap(LEVEL_CONTEXT *ctx, TRX_FILE *file);
RESULT Level_Section_ReadCinematicFrames(LEVEL_CONTEXT *ctx, TRX_FILE *file);
RESULT Level_Section_ReadCamerasAndSinks(LEVEL_CONTEXT *ctx, TRX_FILE *file);
void Level_Section_PrepareTR123FlybyCameras(void);
RESULT Level_Section_ReadFlybyCameras(LEVEL_CONTEXT *ctx, TRX_FILE *file);
RESULT Level_Section_ReadItems(LEVEL_CONTEXT *ctx, TRX_FILE *file);
RESULT Level_Section_ReadDemoData(LEVEL_CONTEXT *ctx, TRX_FILE *file);
RESULT Level_Section_ReadSoundSources(LEVEL_CONTEXT *ctx, TRX_FILE *file);
RESULT Level_Section_ReadSamples(LEVEL_CONTEXT *ctx, TRX_FILE *file);
