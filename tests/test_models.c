#include "test.h"
#include "yokipet/file.h"
#include "yokipet/model.h"
#include "yokipet/path.h"

#include <string.h>

static bool png_signature(const char *path) {
    FILE *file = yokipet_file_open(path, "rb");
    if (!file) return false;
    unsigned char actual[8] = {0};
    const unsigned char expected[8] = {137, 80, 78, 71, 13, 10, 26, 10};
    bool valid = fread(actual, 1, sizeof(actual), file) == sizeof(actual) &&
        memcmp(actual, expected, sizeof(actual)) == 0;
    fclose(file);
    return valid;
}

void test_models(void) {
    YokiPetModelCatalog catalog;
    YokiPetError error = {0};
    yokipet_models_init(&catalog);
    CHECK(yokipet_models_scan(&catalog,
        YOKIPET_NATIVE_SOURCE_DIR "/resources/assets/models",
        true, &error) == YOKIPET_OK);
    CHECK(catalog.count == 1);
    const YokiPetModelEntry *standard = yokipet_models_find(&catalog, "standard");
    CHECK(standard != NULL);
    if (standard) {
        CHECK(standard->preset);
        CHECK(strstr(standard->image_path, "pet.png") != NULL);
        CHECK(yokipet_path_is_file(standard->image_path));
        CHECK(png_signature(standard->image_path));
    }
}
