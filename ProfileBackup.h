#pragma once
#include "src/firmware/Types.h"
#include <stddef.h>

namespace soundanomaly {
// V17 single-profile backup: fixed little-endian ESP32/IEEE-754 ABI, hex transport.
// This is an integrity check, not an authenticated or encrypted format.
constexpr uint32_t BACKUP_MAGIC=0x53411701, NAME_MAGIC=0x4e411701;
struct ProfileName {uint32_t hash;char name[LABEL_MAX+1];};
struct ProfileNames {uint32_t magic;ProfileName names[MAX_PROFILES];uint32_t checksum;};
struct ProfileBackup {uint32_t magic,modelSize,scaleSize,fs,window,hop; Model model;ScaleProfile scale;char name[LABEL_MAX+1];uint8_t reserved[3];uint32_t checksum;};
constexpr size_t BACKUP_TEXT=sizeof(ProfileBackup)*2;
enum ProfileAction : uint8_t { PROFILE_LEGACY=0, PROFILE_DELETE=1, PROFILE_REPLACE=2 };
struct ProfileEdit {uint32_t boot,revision,id;ProfileBackup backup;ProfileAction action;uint32_t expectedHash;bool keepOtherHistory;};
struct ProfileView {uint32_t count,revision,sequence;int result;bool error;char names[MAX_PROFILES][LABEL_MAX+1];uint32_t hashes[MAX_PROFILES];};
extern ProfileName profileNames[MAX_PROFILES];
extern ProfileBackup profileCache[MAX_PROFILES];
extern ProfileEdit pendingProfile; extern ProfileView profileView;
extern uint32_t profileRevision,profileSequence; extern int profileResult; extern bool profileNameError,profileCacheUpdating;
void clearProfileMetadata();
bool saveProfileMetadata();
void loadProfileMetadata();
bool validBackup(const ProfileBackup &b);
void encodeBackup(const ProfileBackup &b,char *out);
int hexDigit(char c);
bool decodeBackup(const char *text,ProfileBackup &b);
void refreshProfileCache(bool changed=true);

static_assert(sizeof(ProfileBackup)==3776 && offsetof(ProfileBackup,checksum)==3772,"SA17 backup ABI changed");
static_assert(sizeof(ProfileNames)==136,"Profile-name storage ABI changed");

} // namespace soundanomaly
