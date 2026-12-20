#include "yokipet/pet.h"
#include "yokipet/config.h"
#include "yokipet/image.h"

#include <SDL3/SDL.h>
#include <SDL3/SDL_opengl.h>
#include <stdlib.h>

typedef struct PetVertex {
    float x, y;
    float u, v;
} PetVertex;

static const char *vertex_source =
    "#version 330 core\n"
    "layout(location=0) in vec2 a_pos;\n"
    "layout(location=1) in vec2 a_uv;\n"
    "out vec2 v_uv;\n"
    "void main(){gl_Position=vec4(a_pos,0.0,1.0);v_uv=a_uv;}\n";

static const char *fragment_source =
    "#version 330 core\n"
    "in vec2 v_uv; out vec4 color;\n"
    "uniform sampler2D u_texture;\n"
    "void main(){color=texture(u_texture,v_uv);}\n";

YokiPetPet *yokipet_pet_create(YokiPetError *error) {
    YokiPetPet *pet = calloc(1, sizeof(*pet));
    if (!pet) return NULL;
    if (!yokipet_gl_load(&pet->gl, error)) {
        free(pet);
        return NULL;
    }
    pet->program = yokipet_gl_program(&pet->gl, vertex_source,
        fragment_source, error);
    if (!pet->program) {
        free(pet);
        return NULL;
    }
    pet->gl.gen_vertex_arrays(1, &pet->vao);
    pet->gl.gen_buffers(1, &pet->vbo);
    pet->gl.bind_vertex_array(pet->vao);
    pet->gl.bind_buffer(GL_ARRAY_BUFFER, pet->vbo);
    pet->gl.enable_attribute(0);
    pet->gl.attribute_pointer(0, 2, GL_FLOAT, GL_FALSE, sizeof(PetVertex), NULL);
    pet->gl.enable_attribute(1);
    pet->gl.attribute_pointer(1, 2, GL_FLOAT, GL_FALSE, sizeof(PetVertex),
        (const void *)(sizeof(float) * 2));
    pet->gl.use_program(pet->program);
    int sampler = pet->gl.uniform_location(pet->program, "u_texture");
    if (sampler >= 0) pet->gl.uniform_1i(sampler, 0);
    pet->gl.bind_vertex_array(0);
    return pet;
}

void yokipet_pet_destroy(YokiPetPet *pet) {
    if (!pet) return;
    if (pet->texture) glDeleteTextures(1, &pet->texture);
    if (pet->vbo) pet->gl.delete_buffers(1, &pet->vbo);
    if (pet->vao) pet->gl.delete_vertex_arrays(1, &pet->vao);
    if (pet->timer_program) pet->gl.delete_program(pet->timer_program);
    if (pet->program) pet->gl.delete_program(pet->program);
    free(pet);
}

YokiPetResult yokipet_pet_load(YokiPetPet *pet, const char *path,
    YokiPetError *error) {
    if (!pet || !path) return YOKIPET_ERROR_ARGUMENT;
    int width = 0, height = 0;
    unsigned int texture = yokipet_image_texture_thumbnail(path, YOKIPET_PET_TEXTURE_LIMIT,
        YOKIPET_PET_TEXTURE_LIMIT, &width, &height, error);
    if (!texture || width <= 0 || height <= 0) {
        if (texture) glDeleteTextures(1, &texture);
        return YOKIPET_ERROR_FORMAT;
    }
    if (pet->texture) glDeleteTextures(1, &pet->texture);
    pet->texture = texture;
    pet->width = width;
    pet->height = height;
    return YOKIPET_OK;
}

bool yokipet_pet_ready(const YokiPetPet *pet) {
    return pet && pet->texture && pet->width > 0 && pet->height > 0;
}

/* Separate pass: sample the actual PNG under the glass and keep the digits sharp.
   The local bar coordinates always run left-to-right, even on a mirrored pet. */
static const char *timer_vertex =
    "#version 330 core\n"
    "layout(location=0) in vec2 pos; layout(location=1) in vec2 uv;\n"
    "out vec2 imageUV; out vec2 barUV; flat out vec3 petTint; uniform sampler2D photo;\n"
    "const vec2 corners[6]=vec2[6](vec2(0,0),vec2(1,0),vec2(1,1),vec2(0,0),vec2(1,1),vec2(0,1));\n"
    "void main(){gl_Position=vec4(pos,0,1); imageUV=uv; barUV=corners[gl_VertexID];\n"
    /* Estimate the palette on the six vertices, independent of the bar's pixel size. */
    " vec3 total=vec3(0.); float weight=0.;\n"
    " for(int y=0;y<12;++y) for(int x=0;x<12;++x){\n"
    "   vec4 c=textureLod(photo,(vec2(x,y)+.5)/12.,0.);\n"
    "   float chroma=max(max(c.r,c.g),c.b)-min(min(c.r,c.g),c.b);\n"
    "   float w=c.a*(.15+chroma); total+=c.rgb*w; weight+=w;\n"
    " } petTint=weight>0.?total/weight:vec3(.35);}\n";

static const char *timer_fragment =
    "#version 330 core\n"
    "in vec2 imageUV; in vec2 barUV; flat in vec3 petTint; out vec4 color;\n"
    "uniform sampler2D photo; uniform int digits, selected, running, linked, dark;\n"
    "float segment(vec2 p,vec2 a,vec2 b){vec2 d=b-a;"
    "return length(p-a-d*clamp(dot(p-a,d)/dot(d,d),0.,1.));}\n"
    "float digit(vec2 p,int n){\n"
    " const int masks[10]=int[10](63,6,91,79,102,109,125,7,127,111);\n"
    " const vec2 a[7]=vec2[7](vec2(.16,.12),vec2(.78,.16),vec2(.78,.54),vec2(.16,.88),vec2(.12,.54),vec2(.12,.16),vec2(.16,.50));\n"
    " const vec2 b[7]=vec2[7](vec2(.74,.12),vec2(.78,.46),vec2(.78,.84),vec2(.74,.88),vec2(.12,.84),vec2(.12,.46),vec2(.74,.50));\n"
    " float dist=2.; for(int i=0;i<7;++i) if((masks[n] & (1<<i))!=0) dist=min(dist,segment(p,a[i],b[i]));"
    " return 1.-smoothstep(.055,.095,dist);}\n"
    "void main(){\n"
    " vec2 pos=vec2(barUV.x*8.,barUV.y); int field=clamp(int(floor((pos.x-1.)*.5)),0,2);"
    " float fieldX=pos.x-(2.+2.*float(field)); float ink=0.;"
    " vec3 pen=dark!=0?vec3(1.,.96,.96):vec3(.341,.325,.306);"
    " if(pos.x>=1. && pos.x<7.){"
    " int pair=field==0?digits/10000:(field==1?(digits/100)%100:digits%100);"
    " vec2 d=vec2(fieldX/.70+1.,(pos.y-.5)*1.55+.5);"
    " ink=max(digit(d,pair/10),digit(d-vec2(1,0),pair%10));"
    " float cx=min(abs(pos.x-3.),abs(pos.x-5.));"
    " float colon=length(vec2(cx,min(abs(pos.y-.39),abs(pos.y-.61))));"
    " ink=max(ink,1.-smoothstep(.035,.065,colon));"
    " }else{vec2 p=pos-vec2(pos.x<1.?.50:7.50,.5); float shape;"
    " pen=dark!=0?vec3(.84,.76,1.):vec3(.50,.35,.77);"
    " if(pos.x>=7.){shape=length(max(abs(p)-.105,0.))-.065;"
    " pen=dark!=0?vec3(1.,.64,.73):vec3(.86,.28,.45);}"
    " else if(running!=0){shape=length(vec2(abs(p.x)-.105,max(abs(p.y)-.13,0.)))-.05;}"
    " else{shape=max(-p.x-.14,abs(p.y)*1.75+p.x-.22);}"
    " ink=1.-smoothstep(-.013,.013,shape);}\n"
    " vec2 stepUV=vec2(length(dFdx(imageUV)),length(dFdy(imageUV)))*3.; vec4 sum=vec4(0); float weights=0.;"
    " for(int j=-2;j<=2;++j)for(int i=-2;i<=2;++i){float w=exp(-.38*float(i*i+j*j));"
    " vec2 uv=imageUV+vec2(i,j)*stepUV; vec4 c=texture(photo,clamp(uv,0.,1.));"
    " if(any(lessThan(uv,vec2(0)))||any(greaterThan(uv,vec2(1)))) c=vec4(0);"
    " sum+=vec4(c.rgb*c.a,c.a)*w; weights+=w;} sum/=weights;\n"
    " vec2 q=abs((barUV-.5)*vec2(8.,1.))-vec2(3.5,0.);"
    " float edge=length(max(q,0.))-.50;"
    " float mask=1.-smoothstep(-fwidth(edge),0.,edge);"
    " vec3 tint=mix(petTint,sum.rgb/max(.001,sum.a),sum.a*.42);"
    " vec3 glass=dark!=0?mix(vec3(.13,.11,.16),tint,.18):mix(vec3(1.,.98,.96),tint,.15);"
    " vec3 pink=vec3(.976,.659,.831);"
    " float rim=smoothstep(-2.*fwidth(edge),-fwidth(edge),edge);"
    " glass=mix(glass,pink,rim*(dark!=0?.22:.45));"
    " if(linked!=0){vec3 status=running!=0?vec3(.957,.478,.741):vec3(.655,.545,.980);"
    " float line=length(vec2(max(0.,abs(pos.x-4.)-.78),pos.y-.9))-.028;"
    " glass=mix(glass,status,1.-smoothstep(-.012,.012,line));}"
    " if(selected==field){vec2 focus=vec2(max(0.,abs(fieldX)-.49),pos.y-.5);"
    " glass=mix(glass,pink,.55*(1.-smoothstep(.35,.38,length(focus))));}"
    " color=vec4(mix(glass,pen,ink),mask*mix(.94,1.,ink));}\n";

static void draw_timer(YokiPetPet *pet, const YokiPetTimerBar *timer, bool running, int vw, int vh,
    float left, float top, float width, float height, bool mirror) {
    if (pet->timer_shader_failed) return;
    if (!pet->timer_program) {
        YokiPetError error = {0};
        pet->timer_program = yokipet_gl_program(&pet->gl, timer_vertex, timer_fragment, &error);
        if (!pet->timer_program) {
            SDL_LogError(SDL_LOG_CATEGORY_RENDER, "Timer display: %s", error.message);
            pet->timer_shader_failed = true;
            return;
        }
        pet->timer_digits_uniform = pet->gl.uniform_location(pet->timer_program, "digits");
        pet->timer_running_uniform = pet->gl.uniform_location(pet->timer_program, "running");
        pet->timer_selected_uniform = pet->gl.uniform_location(pet->timer_program, "selected");
        pet->timer_linked_uniform = pet->gl.uniform_location(pet->timer_program, "linked");
        pet->timer_dark_uniform = pet->gl.uniform_location(pet->timer_program, "dark");
    }
    float w = vw * .84f, h = vh * .118f;
    float x = SDL_clamp(left + .5f * width - w/2, 0, vw-w);
    float y = SDL_clamp(top + .81f * height - h/2, 0, vh-h);
    pet->timer_bounds = (SDL_FRect){x/vw,y/vh,w/vw,h/vh};
    PetVertex vertices[6];
    static const float xs[] = {0,1,1,0,1,0}, ys[] = {0,0,1,0,1,1};
    for (int i=0; i<6; ++i) {
        float px = x + xs[i]*w, py = y + ys[i]*h;
        float u = (px-left)/width;
        vertices[i] = (PetVertex){2*px/vw-1,1-2*py/vh,mirror ? 1-u : u,(py-top)/height};
    }
    pet->gl.use_program(pet->timer_program);
    int digits = timer->parts[0] * 10000 + timer->parts[1] * 100 + timer->parts[2];
    pet->gl.uniform_1i(pet->timer_digits_uniform, digits);
    pet->gl.uniform_1i(pet->timer_running_uniform, running);
    pet->gl.uniform_1i(pet->timer_selected_uniform, timer->selected);
    pet->gl.uniform_1i(pet->timer_linked_uniform, timer->linked);
    pet->gl.uniform_1i(pet->timer_dark_uniform, timer->dark);
    pet->gl.buffer_data(GL_ARRAY_BUFFER, sizeof(vertices), vertices, GL_STREAM_DRAW);
    glDrawArrays(GL_TRIANGLES, 0, 6);
}

void yokipet_pet_draw(YokiPetPet *pet, int pixel_width, int pixel_height,
    bool mirror, const YokiPetModelAdjustment *adjustment, float press,
    const YokiPetTimerBar *timer, bool running) {
    if (!yokipet_pet_ready(pet) || pixel_width < 2 || pixel_height < 2) return;
    if (press < -0.25f) press = -0.25f;
    if (press > 1.15f) press = 1.15f;
    float scale = SDL_min((float)pixel_width / pet->width,
        (float)pixel_height / pet->height);
    if (adjustment) scale *= adjustment->scale_percent / 100.0f;
    float shrink = 1.0f - 0.07f * press;
    float width = pet->width * scale * shrink;
    float height = pet->height * scale * shrink;
    float unit = (float)pixel_height / YOKIPET_PET_BASE_SIZE;
    float offset_x = adjustment ? adjustment->offset_x : 0.0f;
    float offset_y = adjustment ? adjustment->offset_y : 0.0f;
    float center_x = pixel_width * 0.5f + offset_x * unit;
    float center_y = pixel_height * 0.5f + offset_y * unit +
        3.0f * press * unit;
    float left = center_x - width * 0.5f, right = center_x + width * 0.5f;
    float top = center_y - height * 0.5f, bottom = center_y + height * 0.5f;
    float u0 = mirror ? 1.0f : 0.0f, u1 = mirror ? 0.0f : 1.0f;
    PetVertex corners[4] = {
        {left, top, u0, 0.0f}, {right, top, u1, 0.0f},
        {right, bottom, u1, 1.0f}, {left, bottom, u0, 1.0f}};
    static const int order[6] = {0, 1, 2, 0, 2, 3};
    PetVertex vertices[6];
    for (int i = 0; i < 6; ++i) {
        vertices[i] = corners[order[i]];
        vertices[i].x = vertices[i].x / pixel_width * 2.0f - 1.0f;
        vertices[i].y = 1.0f - vertices[i].y / pixel_height * 2.0f;
    }
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glDisable(GL_SCISSOR_TEST);
    glEnable(GL_BLEND);
    pet->gl.blend_func_separate(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA,
        GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    pet->gl.use_program(pet->program);
    pet->gl.bind_vertex_array(pet->vao);
    pet->gl.bind_buffer(GL_ARRAY_BUFFER, pet->vbo);
    pet->gl.buffer_data(GL_ARRAY_BUFFER, sizeof(vertices), vertices, GL_STREAM_DRAW);
    pet->gl.active_texture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, pet->texture);
    glDrawArrays(GL_TRIANGLES, 0, 6);
    if (timer->visible)
        draw_timer(pet, timer, running, pixel_width, pixel_height, left, top, width, height, mirror);
    else pet->timer_bounds = (SDL_FRect){0};
}
