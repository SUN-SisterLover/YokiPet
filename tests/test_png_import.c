#include "test.h"
#include "model_import.h"
#include "model_storage.h"
#include "yokipet/file.h"
#include "yokipet/model.h"
#include "yokipet/path.h"

#include <string.h>

int yokipet_test_failures;

int main(void) {
    const char *root = "png-import-test-data";
    const char *custom = "png-import-test-data/custom-models";
    const char *folder = "png-import-test-source";
    const char *pet = YOKIPET_NATIVE_SOURCE_DIR "/resources/assets/models/standard/pet.png";
    yokipet_model_remove_tree(root, NULL);
    yokipet_model_remove_tree(folder, NULL);
    CHECK(yokipet_path_create_directory(root));
    CHECK(yokipet_path_create_directory(folder));
    char source[YOKIPET_PATH_CAP];
    CHECK(yokipet_path_join(source, sizeof(source), folder, "one.png"));
    CHECK(yokipet_path_copy_file(pet, source));
    CHECK(yokipet_path_join(source, sizeof(source), folder, "two.PNG"));
    CHECK(yokipet_path_copy_file(pet, source));

    YokiPetImportReceipt receipt;
    YokiPetError error = {0};
    CHECK(yokipet_import_install(pet, root, &receipt, &error) == YOKIPET_OK);
    CHECK(receipt.count == 1);
    CHECK(yokipet_import_install(folder, root, &receipt, &error) == YOKIPET_OK);
    CHECK(receipt.count == 2);

    YokiPetModelCatalog catalog;
    yokipet_models_init(&catalog);
    CHECK(yokipet_models_scan(&catalog, custom, false, &error) == YOKIPET_OK);
    CHECK(catalog.count == 3);
    for (size_t i = 0; i < catalog.count; ++i) {
        CHECK(!catalog.entries[i].preset);
        CHECK(yokipet_path_is_file(catalog.entries[i].image_path));
        CHECK(catalog.entries[i].display_name[0]);
    }

    char invalid[YOKIPET_PATH_CAP];
    CHECK(yokipet_path_join(invalid, sizeof(invalid), folder, "invalid.png"));
    FILE *file = yokipet_file_open(invalid, "wb");
    CHECK(file != NULL);
    if (file) {
        fputs("not a png", file);
        fclose(file);
    }
    CHECK(yokipet_import_install(invalid, root, &receipt, &error) == YOKIPET_ERROR_FORMAT);

    CHECK(yokipet_model_remove_tree(root, NULL));
    CHECK(yokipet_model_remove_tree(folder, NULL));
    if (yokipet_test_failures) {
        fprintf(stderr, "%d PNG import checks failed\n", yokipet_test_failures);
        return 1;
    }
    puts("all PNG import checks passed");
    return 0;
}
