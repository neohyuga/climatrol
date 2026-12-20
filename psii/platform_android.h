#ifndef PSII_PLATFORM_ANDROID_H
#define PSII_PLATFORM_ANDROID_H

/* Android-only helpers. The desktop build does not compile platform_android.c. */

#ifdef __ANDROID__
/* Copy a path or a content:// URI onto dest with the atomic writer. 1 on success. */
int psii_android_copy_uri(const char *uri, const char *dest);

/* Write a local save file to a content:// URI from the save dialog. 1 on success. */
int psii_android_export_file(const char *src, const char *uri);

/* Move the task to the background. The save is the caller's job. */
void psii_android_move_to_back(void);
#endif

#endif
