/* Copyright (c) 2026 Tyler Morgan-Wall. MIT; LICENSE.protocol.
 * Consumer-owned native state. No provider or GUI link dependency.
 */
#ifndef RAYRENDER_RIMGUI_ADAPTER_H
#define RAYRENDER_RIMGUI_ADAPTER_H
#include "rimgui/rimgui_r.h"
#include <algorithm>
#include <chrono>
#include <cstring>
#include <cstdio>
#include <string>
#include <stdexcept>
#include <vector>

struct RayrenderGui {
    const rimgui_api_v1 *api = nullptr;
    rimgui_session_handle session = 0;
    rimgui_callback_handle callback = 0;
    rimgui_texture_handle texture = 0;
    char message[512]{};
    rimgui_error_v1 error{sizeof(error),0,message,sizeof(message)};
    std::vector<uint8_t> pixels;
    std::vector<float> display_rgb;
    uint32_t width = 0, height = 0;
    uint64_t version = 0;
    size_t samples = 0, objects = 0;
    double progress = 0, exposure = 1;
    int32_t haze = 0, altitude = 0;
    bool can_edit = false, has_atmosphere = false, deferred = false;
    bool close_requested = false, request_render = false, request_reset = false;
    bool atmosphere_pending = false, exposure_pending = false;
    std::chrono::steady_clock::time_point last_step{};

    int32_t acquire(SEXP handle) {
        int32_t status = rimgui_api_from_R_v1(handle,sizeof(rimgui_api_v1),
            RIMGUI_CAP_RGBA8|RIMGUI_CAP_WIDGETS,&api);
        if(status) return status;
        return (api->header.capabilities & RIMGUI_CAP_NATIVE) ? RIMGUI_OK : RIMGUI_BACKEND_NOT_BUILT;
    }
    static bool expected_unavailability(int32_t status) {
        return status==RIMGUI_ABI || status==RIMGUI_BACKEND_NOT_BUILT || status==RIMGUI_BACKEND_INIT;
    }
    int32_t open(uint32_t w,uint32_t h) {
        width=w; height=h;
        rimgui_session_desc_v1 desc{sizeof(desc),0,"rayrender",9,1100,760};
        int32_t status=api->open(&desc,&session,&error);
        if(status) return status;
        rimgui_callback_v1 client{sizeof(client),1,draw,this};
        status=api->register_callback(session,&client,&callback,&error);
        if(status) close();
        return status;
    }
    void check(int32_t status) {
        if(status) throw std::runtime_error(std::string("rayrender native GUI: ") +
            (message[0] ? message : "provider operation failed"));
    }
    void publish() {
        rimgui_image_v1 image{sizeof(image),width,height,RIMGUI_TOP_LEFT,RIMGUI_RGBA,
            RIMGUI_OPAQUE,RIMGUI_DISPLAY_ENCODED,static_cast<uint64_t>(width)*4,
            static_cast<uint64_t>(pixels.size()),++version,pixels.data()};
        check(texture ? api->texture_update(session,texture,&image,&error) :
                        api->texture_create(session,&image,&texture,&error));
    }
    bool poll(bool force=false) {
        if(!session || close_requested) return close_requested;
        auto now=std::chrono::steady_clock::now();
        if(!force && now-last_step<std::chrono::milliseconds(16)) return false;
        last_step=now;
        rimgui_step_v1 result{};result.struct_size=sizeof(result);
        check(api->step(session,&result,&error));
        close_requested=result.close_requested!=0;
        return close_requested;
    }
    void close() noexcept {
        // Also called by explicit R_UnwindProtect cleanup, never a finalizer.
        if(session&&api) api->close(&session,nullptr);
        callback=0;texture=0;api=nullptr;
    }
    static rimgui_widget_v1 widget(uint32_t kind,uint64_t id,const char *label) {
        rimgui_widget_v1 value{};value.struct_size=sizeof(value);
        value.kind=kind;value.id=id;value.label=label;
        value.label_length=static_cast<uint32_t>(std::strlen(label));value.speed=.01;
        return value;
    }
    static int32_t draw(const rimgui_api_v1 *api,rimgui_session_handle session,
                        void *userdata,rimgui_error_v1 *error) noexcept {
        try { return static_cast<RayrenderGui*>(userdata)->draw_impl(api,session,error); }
        catch(...) { return RIMGUI_CALLBACK_ERROR; }
    }
    int32_t draw_impl(const rimgui_api_v1 *table,rimgui_session_handle owner,rimgui_error_v1 *err) {
        rimgui_widget_v1 w{};
        rimgui_item_v1 item{sizeof(item),0};
        int32_t status;
#define DRAW() do { status=table->widget(owner,&w,&item,err);if(status)return status; } while(0)
#define SIMPLE(kind,id,label) do { w=widget(kind,id,label);DRAW(); } while(0)
        w=widget(RIMGUI_WINDOW_BEGIN,1,"Render controls");
        w.width=300;w.height=700;w.x=12;w.y=12;w.options=RIMGUI_WINDOW_POSITION;DRAW();
        if(item.flags&RIMGUI_VISIBLE) {
            SIMPLE(RIMGUI_TEXT,0,"CPU progressive render");
            char detail[128];
            std::snprintf(detail,sizeof(detail),"%zu scene objects | %zu samples",objects,samples);
            SIMPLE(RIMGUI_TEXT,0,detail);
            w=widget(RIMGUI_PROGRESS,2,"Progress");w.fraction=progress;w.width=260;w.height=18;DRAW();
            w=widget(RIMGUI_DOUBLE,3,"Exposure");w.numbers=&exposure;w.count=1;
            w.minimum=.001;w.maximum=1024;w.speed=.01;DRAW();
            exposure_pending=exposure_pending || (item.flags&RIMGUI_CHANGED);
            if(can_edit) {
                SIMPLE(RIMGUI_BUTTON,4,"Reset camera");
                request_reset=request_reset || (item.flags&RIMGUI_CHANGED);
                if(deferred) {
                    SIMPLE(RIMGUI_BUTTON,5,"Start final render");
                    request_render=request_render || (item.flags&RIMGUI_CHANGED);
                }
                if(has_atmosphere) {
                    SIMPLE(RIMGUI_SEPARATOR,0,"");
                    SIMPLE(RIMGUI_TEXT,0,"Atmosphere");
                    w=widget(RIMGUI_CHECKBOX,6,"Haze");w.integers=&haze;w.count=1;DRAW();
                    if(item.flags&RIMGUI_CHANGED) { if(haze)altitude=1;atmosphere_pending=true; }
                    w=widget(RIMGUI_CHECKBOX,7,"Altitude queries");w.integers=&altitude;w.count=1;DRAW();
                    if(item.flags&RIMGUI_CHANGED) { if(!altitude)haze=0;atmosphere_pending=true; }
                }
            }
            SIMPLE(RIMGUI_BUTTON,8,"Cancel render");
            if(item.flags&RIMGUI_CHANGED) { status=table->request_close(owner,err);if(status)return status; }
        }
        SIMPLE(RIMGUI_WINDOW_END,0,"");
        w=widget(RIMGUI_WINDOW_BEGIN,9,"Rendered image");
        w.width=760;w.height=700;w.x=325;w.y=12;w.options=RIMGUI_WINDOW_POSITION;DRAW();
        if(item.flags&RIMGUI_VISIBLE) {
            if(texture) { w=widget(RIMGUI_IMAGE,10,"");w.texture=texture;w.height=620;DRAW(); }
            else { SIMPLE(RIMGUI_TEXT,0,"Waiting for the first completed sample"); }
        }
        SIMPLE(RIMGUI_WINDOW_END,0,"");
#undef SIMPLE
#undef DRAW
        return RIMGUI_OK;
    }
};
#endif
