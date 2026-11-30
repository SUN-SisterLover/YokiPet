#include "test.h"
#include "model_storage.h"
#include "runtime.h"
#include "yokipet/audio.h"
#include "yokipet/file.h"
#include "yokipet/path.h"

#include <string.h>

int yokipet_test_failures;

int main(void) {
    const char *root = "sound-test-data";
    const char *source = YOKIPET_NATIVE_SOURCE_DIR "/resources/assets/press.wav";
    yokipet_model_remove_tree(root, NULL);
    CHECK(yokipet_path_create_directory(root));
    static YokiPetApp app;
    yokipet_config_defaults(&app.config);
    snprintf(app.data_root, sizeof(app.data_root), "%s", root);
    app.audio = yokipet_audio_create();
    CHECK(app.audio != NULL);

    YokiPetError error = {0};
    CHECK(yokipet_audio_validate(YOKIPET_NATIVE_SOURCE_DIR "/resources/assets/chime.wav", &error));
    CHECK(yokipet_audio_validate(source, &error));
    CHECK(yokipet_app_import_press_sound(&app, source, &error) == YOKIPET_OK);
    CHECK(strstr(app.config.sound.custom_path, "press.wav") != NULL);
    CHECK(yokipet_path_is_file(app.config.sound.custom_path));
    char installed[YOKIPET_PATH_CAP];
    snprintf(installed, sizeof(installed), "%s", app.config.sound.custom_path);

    char invalid[YOKIPET_PATH_CAP];
    CHECK(yokipet_path_join(invalid, sizeof(invalid), root, "invalid.mp3"));
    FILE *file = yokipet_file_open(invalid, "wb");
    CHECK(file != NULL);
    if (file) {
        fputs("not audio", file);
        fclose(file);
    }
    CHECK(yokipet_app_import_press_sound(&app, invalid, &error) == YOKIPET_ERROR_FORMAT);
    CHECK(strcmp(app.config.sound.custom_path, installed) == 0);

    yokipet_audio_destroy(app.audio);
    CHECK(yokipet_model_remove_tree(root, NULL));
    if (yokipet_test_failures) {
        fprintf(stderr, "%d sound checks failed\n", yokipet_test_failures);
        return 1;
    }
    puts("all sound checks passed");
    return 0;
}
