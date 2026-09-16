#include "internal.h"
#include "imgui_internal.h"
#include "ImGuizmo.h"
#include "../inst/examples/editor_client.h"
#include <cstring>
#include <cstdio>
#include <limits>
#include <cmath>

namespace rimgui {
struct TestState { int calls=0, mode=0; uint64_t callback=0; };
struct Order { int *position; int *output; int value; bool live=true; };
struct ImageVisibility {
    uint64_t texture=0;
    bool collapsed=false, clipped=false;
    uint32_t window_flags=0, image_flags=0;
    int indices=0, viewport_status=0;
};
static int32_t visibility_draw(const rimgui_api_v1 *a,uint64_t h,void *data,rimgui_error_v1 *error) {
    auto &state=*static_cast<ImageVisibility *>(data);
    ImGui::SetNextWindowCollapsed(state.collapsed);
    auto w=editor_widget(RIMGUI_WINDOW_BEGIN,701,"Image visibility");
    w.width=300;w.height=200;
    rimgui_item_v1 item{sizeof(item)};
    auto status=a->widget(h,&w,&item,error);if(status)return status;
    state.window_flags=item.flags;
    if(state.clipped) ImGui::SetCursorPosY(5000);
    auto *draw=ImGui::GetWindowDrawList();int before=draw->IdxBuffer.Size;
    // Deliberately submit an image even when Begin returned hidden. The
    // provider must not bypass clipping or publish a phantom viewport.
    w=editor_widget(RIMGUI_IMAGE,702,"");w.texture=state.texture;w.width=128;w.height=96;
    status=a->widget(h,&w,&item,error);if(status)return status;
    state.image_flags=item.flags;state.indices=draw->IdxBuffer.Size-before;
    rimgui_viewport_v1 viewport{sizeof(viewport)};
    state.viewport_status=a->viewport(h,&viewport,error);
    w=editor_widget(RIMGUI_WINDOW_END,0,"");
    return a->widget(h,&w,&item,error);
}
static int32_t ordered_draw(const rimgui_api_v1 *,uint64_t,void *data,rimgui_error_v1 *) {
    auto &state=*static_cast<Order *>(data);
    if(!state.live || *state.position>=4)return RIMGUI_CALLBACK_ERROR;
    state.output[(*state.position)++]=state.value;return RIMGUI_OK;
}
static int32_t test_draw(const rimgui_api_v1 *a,uint64_t h,void *data,rimgui_error_v1 *error) {
    auto &s=*static_cast<TestState *>(data); ++s.calls;
    if(s.mode==1)return RIMGUI_CALLBACK_ERROR;
    if(s.mode==2)throw std::runtime_error("deliberate consumer failure");
    if(s.mode==3) { IM_ASSERT(false); }
    rimgui_widget_v1 w=editor_widget(RIMGUI_WINDOW_BEGIN,700,"Test");
    rimgui_item_v1 item{sizeof(item)};
    auto status=a->widget(h,&w,&item,error);if(status)return status;
    if(s.mode==4)return RIMGUI_OK; // Deliberate unmatched Begin.
    w=editor_widget(RIMGUI_TEXT,0,"A bounded native frame");
    status=a->widget(h,&w,&item,error);if(status)return status;
    w=editor_widget(RIMGUI_WINDOW_END,0,"");
    status=a->widget(h,&w,&item,error);if(status)return status;
    if(a->unregister_callback(h,&s.callback,error)!=RIMGUI_PHASE)return RIMGUI_INTERNAL;
    rimgui_step_v1 step{sizeof(step)};
    if(a->step(h,&step,error)!=RIMGUI_PHASE)return RIMGUI_INTERNAL;
    rimgui_event_v1 event{sizeof(event),RIMGUI_COMMIT,42,7,1,{3.0,0,0,0}};
    return a->event_push(h,&event,error);
}
int core_tests(char *message,size_t capacity) {
    int checks=0; uint64_t h=0;
    const auto *a=api();
    char buffer[128]{}; rimgui_error_v1 e{sizeof(e),0,buffer,sizeof(buffer)};
#define CHECK(expr) do { ++checks; if(!(expr)) { std::snprintf(message,capacity,"line %d: %s: %s",__LINE__,#expr,buffer); throw Failure(RIMGUI_INTERNAL,message); } } while(0)
    try {
        CHECK(rimgui_validate_api_v1(a,sizeof(a->header),sizeof(*a),RIMGUI_CAP_HEADLESS)==0);
        rimgui_api_header_v1 short_table{sizeof(short_table),1,0,0,RIMGUI_CAP_HEADLESS};
        CHECK(rimgui_validate_api_v1(&short_table,sizeof(short_table),sizeof(*a),0)==RIMGUI_ABI);
        short_table.struct_size=sizeof(*a);short_table.abi_major=2;
        CHECK(rimgui_validate_api_v1(&short_table,sizeof(short_table),sizeof(*a),0)==RIMGUI_ABI);
        CHECK(rimgui_validate_api_v1(nullptr,0,sizeof(*a),0)==RIMGUI_ABI);
        CHECK(rimgui_validate_api_v1(a,4,sizeof(*a),0)==RIMGUI_ABI);
        rimgui_api_v1 older=*a; older.header.abi_minor=0;
        CHECK(rimgui_validate_api_v1(&older,sizeof(older.header),RIMGUI_MEMBER_SIZE(step),0)==0);
        CHECK(rimgui_validate_api_v1(a,sizeof(a->header),sizeof(*a)+8,0)==RIMGUI_ABI);
        rimgui_session_desc_v1 desc{sizeof(desc),RIMGUI_HEADLESS,"Core test",9,800,600};
        desc.struct_size=4;CHECK(a->open(&desc,&h,&e)==RIMGUI_INVALID);desc.struct_size=sizeof(desc);
        desc.width=0;CHECK(a->open(&desc,&h,&e)==RIMGUI_INVALID);desc.width=800;
        inject_failure(1);CHECK(a->open(&desc,&h,&e)==RIMGUI_MEMORY);CHECK(h==0);
        inject_failure(2);CHECK(a->open(&desc,&h,&e)==RIMGUI_BACKEND_INIT);CHECK(h==0);
        CHECK(a->open(&desc,&h,&e)==0);
        uint64_t other=0;CHECK(a->open(&desc,&other,&e)==RIMGUI_BUSY);
        rimgui_step_v1 result{sizeof(result)};
        CHECK(a->step(UINT64_MAX,&result,&e)==RIMGUI_STALE);
        rimgui_widget_v1 w=editor_widget(RIMGUI_TEXT,0,"wrong phase");rimgui_item_v1 item{sizeof(item)};
        CHECK(a->widget(h,&w,&item,&e)==RIMGUI_PHASE);
        uint8_t pixels[20]={255,0,0,255,0,255,0,255,0,0,0,0,0,0,255,255,255,255,255,255};
        rimgui_image_v1 image{sizeof(image),2,2,RIMGUI_TOP_LEFT,RIMGUI_RGBA,RIMGUI_OPAQUE,RIMGUI_DISPLAY_ENCODED,12,sizeof(pixels),1,pixels};
        uint64_t tex=0;CHECK(a->texture_create(h,&image,&tex,&e)==0);
        CHECK(test_texture(h,tex).pixels[0]==255 && test_texture(h,tex).pixels[10]==255);
        image.buffer_length=19;CHECK(a->texture_update(h,tex,&image,&e)==RIMGUI_INVALID);image.buffer_length=20;
        image.row_stride=UINT64_MAX;CHECK(a->texture_update(h,tex,&image,&e)==RIMGUI_INVALID);image.row_stride=12;
        image.width=UINT32_MAX;CHECK(a->texture_update(h,tex,&image,&e)==RIMGUI_INVALID);image.width=2;
        image.row_stride=7;CHECK(a->texture_update(h,tex,&image,&e)==RIMGUI_INVALID);image.row_stride=12;
        image.pixels=nullptr;CHECK(a->texture_update(h,tex,&image,&e)==RIMGUI_INVALID);image.pixels=pixels;
        image.color_space=99;CHECK(a->texture_update(h,tex,&image,&e)==RIMGUI_INVALID);image.color_space=1;
        image.origin=RIMGUI_BOTTOM_LEFT;image.channels=RIMGUI_BGRA;++image.version;
        CHECK(a->texture_update(h,tex,&image,&e)==0);
        CHECK(test_texture(h,tex).pixels[0]==255 && test_texture(h,tex).pixels[2]==0 && test_texture(h,tex).pixels[3]==255);
        inject_failure(1);++image.version;CHECK(a->texture_update(h,tex,&image,&e)==RIMGUI_MEMORY);
        CHECK(a->texture_update(h,tex,&image,&e)==0);
        auto stale_tex=tex;CHECK(a->texture_destroy(h,&tex,&e)==0);CHECK(tex==0);CHECK(a->texture_destroy(h,&tex,&e)==0);
        CHECK(a->texture_update(h,stale_tex,&image,&e)==RIMGUI_STALE);
        TestState state; rimgui_callback_v1 cb{sizeof(cb),1,test_draw,&state};
        CHECK(a->register_callback(h,&cb,&state.callback,&e)==0);
        CHECK(a->step(h,&result,&e)==0);CHECK(state.calls==1&&result.frame==1);
        rimgui_event_v1 event{sizeof(event)};
        CHECK(a->event_poll(h,&event,&e)==0);CHECK(event.application_id==42&&event.values[0]==3.0);
        CHECK(a->event_poll(h,&event,&e)==RIMGUI_EMPTY);
        auto stale_callback=state.callback;CHECK(a->unregister_callback(h,&state.callback,&e)==0);CHECK(state.callback==0);
        CHECK(a->unregister_callback(h,&state.callback,&e)==0);
        CHECK(a->unregister_callback(h,&stale_callback,&e)==RIMGUI_STALE);
        CHECK(a->step(h,&result,&e)==0);CHECK(state.calls==1);
        int position=0,order[4]={};Order first{&position,order,1},second{&position,order,2};
        uint64_t one=0,two=0;
        rimgui_callback_v1 order_cb{sizeof(order_cb),1,ordered_draw,&first};
        CHECK(a->register_callback(h,&order_cb,&one,&e)==0);order_cb.userdata=&second;
        CHECK(a->register_callback(h,&order_cb,&two,&e)==0);
        CHECK(a->step(h,&result,&e)==0);CHECK(position==2 && order[0]==1 && order[1]==2);
        CHECK(a->unregister_callback(h,&one,&e)==0);first.live=false;
        CHECK(a->step(h,&result,&e)==0);CHECK(position==3&&order[2]==2);
        CHECK(a->unregister_callback(h,&two,&e)==0);second.live=false;
        CHECK(a->step(h,&result,&e)==0);CHECK(position==3);
        int32_t thread_result=0;
        std::thread worker([&]{thread_result=a->step(h,&result,nullptr);});worker.join();
        CHECK(thread_result==RIMGUI_WRONG_THREAD);
        auto stale_session=h;CHECK(a->close(&h,&e)==0);CHECK(h==0);CHECK(a->close(&h,&e)==0);
        CHECK(a->step(stale_session,&result,&e)==RIMGUI_STALE);
        for(int mode=1;mode<=4;++mode) {
            CHECK(a->open(&desc,&h,&e)==0); state={};state.mode=mode;
            CHECK(a->register_callback(h,&cb,&state.callback,&e)==0);
            CHECK(a->step(h,&result,&e)!=0);CHECK(a->step(h,&result,&e)==RIMGUI_INTERNAL);
            CHECK(a->close(&h,&e)==0);
        }
        CHECK(a->open(&desc,&h,&e)==0);inject_failure(3);CHECK(a->step(h,&result,&e)==RIMGUI_INTERNAL);CHECK(a->close(&h,&e)==0);
        // Full independent C editor constructs widgets, texture and ImGuizmo.
        for(int ortho=0;ortho<=1;++ortho) {
            desc.width=1100;desc.height=760;
            CHECK(a->open(&desc,&h,&e)==0);
            auto client=std::make_unique<editor_client>();editor_init(client.get(),a,h);client->orthographic=ortho;
            CHECK(editor_upload(client.get(),&e)==0);
            rimgui_callback_v1 client_cb{sizeof(client_cb),1,editor_draw,client.get()};
            CHECK(a->register_callback(h,&client_cb,&client->callback,&e)==0);
            for(int frame=0;frame<3;++frame) CHECK(a->step(h,&result,&e)==0);
            auto &v=client->last_viewport;
            float mx=v.x+v.width*0.5f, my=v.y+v.height*0.5f;
            ImGui::GetIO().AddMousePosEvent(mx,my);
            CHECK(a->step(h,&result,&e)==0);
            ImGui::GetIO().AddMouseButtonEvent(0,true);
            CHECK(a->step(h,&result,&e)==0);
            CHECK(client->last_gizmo_flags&RIMGUI_BEGIN);
            ImGui::GetIO().AddMousePosEvent(mx+25,my);
            CHECK(a->step(h,&result,&e)==0);
            std::snprintf(buffer,sizeof(buffer),"flags=%u x=%g owns=%u mouse=%g,%g active=%d",client->last_gizmo_flags,client->model[12],client->last_viewport.widget_owns_mouse,ImGui::GetIO().MousePos.x,ImGui::GetIO().MousePos.y,ImGui::IsAnyItemActive());
            CHECK(client->last_gizmo_flags&RIMGUI_UPDATE);
            CHECK(client->model[12]>0);
            ImGui::GetIO().AddMouseButtonEvent(0,false);
            CHECK(a->step(h,&result,&e)==0);
            CHECK(client->last_gizmo_flags&RIMGUI_COMMIT);
            editor_identity(client->model);
            ImGui::GetIO().AddMousePosEvent(mx,my);
            CHECK(a->step(h,&result,&e)==0);
            ImGui::GetIO().AddMouseButtonEvent(0,true);
            CHECK(a->step(h,&result,&e)==0);
            ImGui::GetIO().AddMousePosEvent(mx+30,my);
            CHECK(a->step(h,&result,&e)==0);
            ImGui::GetIO().AddKeyEvent(ImGuiKey_Escape,true);
            CHECK(a->step(h,&result,&e)==0);
            CHECK(client->last_gizmo_flags&RIMGUI_CANCEL);
            CHECK(client->model[12]==0);
            ImGui::GetIO().AddKeyEvent(ImGuiKey_Escape,false);
            ImGui::GetIO().AddMouseButtonEvent(0,false);
            CHECK(a->step(h,&result,&e)==0);
            // Exercise actual scale handles, including a rotated local basis.
            client->operation=2;
            for(int rotated=0;rotated<=1;++rotated) for(int axis=0;axis<3;++axis) {
                const float cosine=rotated?0.8660254f:1.f,sine=rotated?0.5f:0.f;
                editor_identity(client->model);
                client->model[0]=cosine;client->model[1]=sine;
                client->model[4]=-sine;client->model[5]=cosine;
                const float dx=axis==0?cosine:axis==1?-sine:1.f;
                const float dy=axis==0?-sine:axis==1?-cosine:0.f;
                const float sx=mx+(axis==2?0.f:35.f*dx);
                const float sy=my+(axis==2?0.f:35.f*dy);
                ImGui::GetIO().AddMousePosEvent(sx,sy);
                CHECK(a->step(h,&result,&e)==0);
                ImGui::GetIO().AddMouseButtonEvent(0,true);
                CHECK(a->step(h,&result,&e)==0);
                CHECK(client->last_gizmo_flags&RIMGUI_BEGIN);
                ImGui::GetIO().AddMousePosEvent(sx+25*dx,sy+25*dy);
                CHECK(a->step(h,&result,&e)==0);
                bool finite=true;for(float value:client->model)finite=finite&&std::isfinite(value);
                std::snprintf(buffer,sizeof(buffer),"scale axis=%d ortho=%d rotated=%d diagonal=%g,%g,%g flags=%u",axis,ortho,rotated,client->model[0],client->model[5],client->model[10],client->last_gizmo_flags);
                CHECK(finite);
                CHECK(client->last_gizmo_flags&RIMGUI_UPDATE);
                for(int column=0;column<3;++column) {
                    float length=0;
                    for(int row=0;row<3;++row)length+=client->model[4*column+row]*client->model[4*column+row];
                    length=std::sqrt(length);
                    CHECK((axis==2||column==axis)?length>1.2f:std::abs(length-1.f)<0.0001f);
                }
                CHECK(client->model[12]==0&&client->model[13]==0&&client->model[14]==0);
                ImGui::GetIO().AddMouseButtonEvent(0,false);
                CHECK(a->step(h,&result,&e)==0);
                CHECK(client->last_gizmo_flags&RIMGUI_COMMIT);
            }
            // These off-handle hits previously selected X and divided by zero.
            for(int side=-1;side<=1;side+=2) {
                editor_identity(client->model);
                float original[16];std::memcpy(original,client->model,sizeof(original));
                const float px=mx+side*44.75f,py=my+side*59.75f;
                ImGui::GetIO().AddMousePosEvent(px,py);
                CHECK(a->step(h,&result,&e)==0);
                ImGui::GetIO().AddMouseButtonEvent(0,true);
                CHECK(a->step(h,&result,&e)==0);
                CHECK(!(client->last_gizmo_flags&RIMGUI_BEGIN));
                ImGui::GetIO().AddMousePosEvent(px+20,py);
                CHECK(a->step(h,&result,&e)==0);
                CHECK(std::memcmp(original,client->model,sizeof(original))==0);
                ImGui::GetIO().AddMouseButtonEvent(0,false);
                CHECK(a->step(h,&result,&e)==0);
            }
            // Invalid library output cancels only the drag, without poisoning
            // the authoritative model, draw buffers, session or next drag.
            for(int failure=4;failure<=5;++failure) {
                editor_identity(client->model);
                float original[16];std::memcpy(original,client->model,sizeof(original));
                ImGui::GetIO().AddMousePosEvent(mx,my);
                CHECK(a->step(h,&result,&e)==0);
                ImGui::GetIO().AddMouseButtonEvent(0,true);
                CHECK(a->step(h,&result,&e)==0);
                CHECK(client->last_gizmo_flags&RIMGUI_BEGIN);
                ImGui::GetIO().AddMousePosEvent(mx+25,my);
                CHECK(a->step(h,&result,&e)==0);
                CHECK(client->model[0]>1);
                inject_failure(failure);
                CHECK(a->step(h,&result,&e)==0);
                CHECK(client->last_gizmo_flags&RIMGUI_CANCEL);
                CHECK(!(client->last_gizmo_flags&(RIMGUI_ACTIVE|RIMGUI_COMMIT)));
                CHECK(std::memcmp(original,client->model,sizeof(original))==0);
                CHECK(a->step(h,&result,&e)==0);
                ImGui::GetIO().AddMouseButtonEvent(0,false);
                CHECK(a->step(h,&result,&e)==0);
            }
            auto *viewport_window=ImGui::FindWindowByName("Viewport###19");
            CHECK(viewport_window!=nullptr);
            ImGui::SetWindowCollapsed("Viewport###19",true);
            CHECK(a->step(h,&result,&e)==0);
            CHECK(viewport_window->Collapsed);
            CHECK(client->last_viewport.width==0&&client->last_gizmo_flags==0);
            const int hidden_indices=viewport_window->DrawList->IdxBuffer.Size;
            for(int selected: {0,1,0,1}) {
                client->selected=selected;
                CHECK(a->step(h,&result,&e)==0);
                CHECK(viewport_window->DrawList->IdxBuffer.Size==hidden_indices);
                CHECK(client->last_viewport.width==0&&client->last_gizmo_flags==0);
            }
            ImGui::SetWindowCollapsed("Viewport###19",false);
            CHECK(a->step(h,&result,&e)==0);
            CHECK(client->last_viewport.width>0);
            // Hiding the viewport during a drag must release capture. Reopening
            // with the button still held must not restart the old interaction.
            editor_identity(client->model);client->operation=0;
            mx=client->last_viewport.x+client->last_viewport.width*.5f;
            my=client->last_viewport.y+client->last_viewport.height*.5f;
            ImGui::GetIO().AddMousePosEvent(mx,my);
            CHECK(a->step(h,&result,&e)==0);
            ImGui::GetIO().AddMouseButtonEvent(0,true);
            CHECK(a->step(h,&result,&e)==0);
            CHECK(client->last_gizmo_flags&RIMGUI_BEGIN);
            ImGui::GetIO().AddMousePosEvent(mx+25,my);
            CHECK(a->step(h,&result,&e)==0);
            CHECK(client->last_gizmo_flags&RIMGUI_UPDATE);
            float hidden_model[16];std::memcpy(hidden_model,client->model,sizeof(hidden_model));
            ImGui::SetWindowCollapsed("Viewport###19",true);
            CHECK(a->step(h,&result,&e)==0);
            CHECK(!ImGuizmo::IsUsingAny());
            ImGui::SetWindowCollapsed("Viewport###19",false);
            ImGui::GetIO().AddMousePosEvent(mx+60,my);
            CHECK(a->step(h,&result,&e)==0);
            CHECK(!(client->last_gizmo_flags&(RIMGUI_BEGIN|RIMGUI_ACTIVE|RIMGUI_COMMIT)));
            CHECK(std::memcmp(hidden_model,client->model,sizeof(hidden_model))==0);
            ImGui::GetIO().AddMouseButtonEvent(0,false);
            CHECK(a->step(h,&result,&e)==0);
            editor_identity(client->model);
            CHECK(a->unregister_callback(h,&client->callback,&e)==0);
            // Column-major translation must move the asymmetric point right.
            int x0,y0,x1,y1;float point[4]={0,0,0,1};
            editor_project(client.get(),point,&x0,&y0);client->model[12]=0.5f;
            editor_project(client.get(),point,&x1,&y1);CHECK(x1>x0&&y1==y0);
            editor_identity(client->model);client->model[0]=0;client->model[1]=1;client->model[4]=-1;client->model[5]=0;
            float right[4]={1,0,0,1};editor_project(client.get(),right,&x1,&y1);CHECK(x1==x0&&y1<y0);
            CHECK(a->close(&h,&e)==0);
        }
        CHECK(a->open(&desc,&h,&e)==0);
        ImageVisibility visibility;
        CHECK(a->texture_create(h,&image,&visibility.texture,&e)==0);
        rimgui_callback_v1 visibility_cb{sizeof(visibility_cb),1,visibility_draw,&visibility};
        CHECK(a->register_callback(h,&visibility_cb,&tex,&e)==0);
        for(int mode: {0,1,2,0}) {
            visibility.collapsed=mode==1;visibility.clipped=mode==2;
            for(int frame=0;frame<2;++frame) CHECK(a->step(h,&result,&e)==0);
            CHECK(bool(visibility.window_flags&RIMGUI_VISIBLE)==!visibility.collapsed);
            CHECK(bool(visibility.image_flags&RIMGUI_VISIBLE)==(mode==0));
            CHECK((visibility.indices>0)==(mode==0));
            CHECK(visibility.viewport_status==(mode==0?RIMGUI_OK:RIMGUI_PHASE));
        }
        CHECK(a->close(&h,&e)==0);
        return checks;
    } catch(const std::exception &x) {
        if(h)a->close(&h,nullptr);
        if(!message[0])std::snprintf(message,capacity,"%s",x.what());
        return -1;
    } catch(...) { if(h)a->close(&h,nullptr);std::snprintf(message,capacity,"Unknown test failure");return -1; }
#undef CHECK
}
}
