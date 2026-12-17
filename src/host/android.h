/* The Android app's start (android.c). */
#ifndef CIV2_ANDROID_H
#define CIV2_ANDROID_H

/* The app's internal storage ("/data/user/0/org.openciv2.game/files"). */
const char *android_files_dir(void);
/* The game's data copied out of the APK where it has not been yet: 1 if done. */
int android_prepare(void);

#endif
