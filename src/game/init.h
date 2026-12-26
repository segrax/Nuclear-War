/* init.h: the init functions of the game, in address order. */
#ifndef NW_INIT_H
#define NW_INIT_H

#include "globals.h"

/* 0x9a20b2 Unpack_ByteRun — decode one ByteRun1 (.z) plane of dstLen bytes, advancing *src and *dst; returns 1. */
short Unpack_ByteRun(unsigned char **src, unsigned char **dst, short srcLen, short dstLen);
/* 0x9a214c KeyDisk_Check — the copy protection: read and verify the key disk's raw track; 1 for a genuine key disk. */
short KeyDisk_Check(char *driveName);
/* 0x9a2226 KeyDisk_Alloc — allocate the InfoData, the raw-track buffers, the volume-name buffer and the IORequest. */
short KeyDisk_Alloc(void);
/* 0x9a2304 KeyDisk_ParseDrive — "df0:".."df3:" gives the unit number, anything else -1 (a volume name). */
short KeyDisk_ParseDrive(char *name);
/* 0x9a2356 KeyDisk_GetCurrentVolume — store the name of the volume holding the current directory ("Name:") in keyDiskVolumeName. */
short KeyDisk_GetCurrentVolume(void);
/* 0x9a2470 KeyDisk_GetUnitOfVolume — the trackdisk unit of the drive holding `volumeName`, or -1 if it is not mounted. */
short KeyDisk_GetUnitOfVolume(char *volumeName);
/* 0x9a24ee KeyDisk_OpenDevice — open trackdisk.device on `unit`; keyDiskDeviceOpen records success. */
short KeyDisk_OpenDevice(short unit);
/* 0x9a253e KeyDisk_VerifyTrack — check the "MJG" 0x0003 "MJG" signature, then that the weak bytes change on re-reads. */
short KeyDisk_VerifyTrack(void);
/* 0x9a2796 KeyDisk_ReadRawTrack — raw-read track 0x9f, find the sync and copy 0x30 bit-aligned bytes; 1 if found. */
short KeyDisk_ReadRawTrack(void);
/* 0x9a29a6 KeyDisk_MotorOff — TD_MOTOR with length 0: switch the drive motor off. */
void KeyDisk_MotorOff(void);
/* 0x9a29cc Mfm_DecodeByte — the data bits (6, 4, 2, 0) of the MFM byte pair hi, lo as one byte. */
unsigned char Mfm_DecodeByte(short mfmHi, short mfmLo);
/* 0x9a2a58 KeyDisk_CheckVolumeName — 1 if the volume recorded by KeyDisk_GetCurrentVolume is still mounted. */
short KeyDisk_CheckVolumeName(void);
/* 0x9a2a8c KeyDisk_Cleanup — free the key-disk buffers, close the device and delete the IORequest and port. */
void KeyDisk_Cleanup(void);
/* 0x9a30ae Palette_FadeOutToBlack — step every colour of currentPalette down to black, two steps per frame. */
void Palette_FadeOutToBlack(void);
/* 0x9a31ca Game_Init — open the font, screen and window, create the picture buffers, offset tables, save buffers,
   buzz sample and sounds, and set up the double buffer. */
void Game_Init(void);

#endif
