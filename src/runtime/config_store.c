#include "runtime.h"
#include "yokipet/path.h"

#include <string.h>

#define SAVE_DELAY_NS 300000000ull
#define RETRY_DELAY_NS 1000000000ull

static uint64_t hash_bytes(uint64_t hash, const void *data, size_t size) {
    const unsigned char *bytes = data;
    for (size_t i = 0; i < size; ++i) {
        hash ^= bytes[i];
        hash *= 1099511628211ull;
    }
    return hash;
}

static uint64_t preferences_hash(const YokiPetConfig *config) {
    uint64_t hash = 1469598103934665603ull;
#define HASH_FIELD(field) hash = hash_bytes(hash, &(field), sizeof(field))
    HASH_FIELD(config->model);
    HASH_FIELD(config->sound);
    HASH_FIELD(config->window.pass_through);
    HASH_FIELD(config->window.always_on_top);
    HASH_FIELD(config->window.hide_on_hover);
    HASH_FIELD(config->window.keep_in_screen);
    HASH_FIELD(config->window.hide_delay_seconds);
    HASH_FIELD(config->app);
    HASH_FIELD(config->shortcuts);
    HASH_FIELD(config->adjustment_count);
    hash = hash_bytes(hash, config->adjustments,
        config->adjustment_count * sizeof(config->adjustments[0]));
#undef HASH_FIELD
    return hash;
}

static uint64_t session_hash(const YokiPetConfig *config) {
    uint64_t hash = 1469598103934665603ull;
#define HASH_FIELD(field) hash = hash_bytes(hash, &(field), sizeof(field))
    HASH_FIELD(config->window.visible);
    HASH_FIELD(config->window.scale_percent);
    HASH_FIELD(config->window.opacity_percent);
    HASH_FIELD(config->window.x);
    HASH_FIELD(config->window.y);
    HASH_FIELD(config->window.width);
    HASH_FIELD(config->window.height);
    HASH_FIELD(config->current_model);
#undef HASH_FIELD
    return hash;
}

void yokipet_config_store_initialize(YokiPetApp *app) {
    uint64_t preferences = preferences_hash(&app->config);
    uint64_t session = session_hash(&app->config);
    app->preferences_observed_hash = preferences;
    app->session_observed_hash = session;
    app->preferences_saved_hash = app->preferences_store_valid ? preferences : 0;
    app->session_saved_hash = app->session_store_valid ? session : 0;
}

static bool save_preferences(YokiPetApp *app, uint64_t hash) {
    YokiPetError error = {0};
    if (yokipet_preferences_save(app->preferences_path,
        &app->config, &error) != YOKIPET_OK) {
        SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "%s", error.message);
        return false;
    }
    app->preferences_saved_hash = hash;
    return true;
}

static bool save_session(YokiPetApp *app, uint64_t hash) {
    YokiPetError error = {0};
    if (yokipet_session_save(app->session_path,
        &app->config, &error) != YOKIPET_OK) {
        SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "%s", error.message);
        return false;
    }
    app->session_saved_hash = hash;
    return true;
}

void yokipet_config_store_update(YokiPetApp *app, uint64_t now) {
    if (!app || app->smoke || !app->preferences_path[0] || !app->session_path[0]) return;
    uint64_t preferences = preferences_hash(&app->config);
    uint64_t session = session_hash(&app->config);
    if (preferences != app->preferences_observed_hash) {
        app->preferences_observed_hash = preferences;
        app->preferences_save_due_ns = now + SAVE_DELAY_NS;
    } else if (preferences != app->preferences_saved_hash &&
        !app->preferences_save_due_ns) app->preferences_save_due_ns = now + SAVE_DELAY_NS;
    if (session != app->session_observed_hash) {
        app->session_observed_hash = session;
        app->session_save_due_ns = now + SAVE_DELAY_NS;
    } else if (session != app->session_saved_hash &&
        !app->session_save_due_ns) app->session_save_due_ns = now + SAVE_DELAY_NS;
    if (app->preferences_save_due_ns && now >= app->preferences_save_due_ns)
        app->preferences_save_due_ns = save_preferences(app, preferences)
            ? 0 : now + RETRY_DELAY_NS;
    if (app->session_save_due_ns && now >= app->session_save_due_ns)
        app->session_save_due_ns = save_session(app, session)
            ? 0 : now + RETRY_DELAY_NS;
}

void yokipet_config_store_flush(YokiPetApp *app) {
    if (!app || app->smoke || !app->preferences_path[0] || !app->session_path[0]) return;
    uint64_t preferences = preferences_hash(&app->config);
    uint64_t session = session_hash(&app->config);
    if (preferences != app->preferences_saved_hash) save_preferences(app, preferences);
    if (session != app->session_saved_hash) save_session(app, session);
    app->preferences_observed_hash = preferences;
    app->session_observed_hash = session;
    app->preferences_save_due_ns = app->session_save_due_ns = 0;
}
