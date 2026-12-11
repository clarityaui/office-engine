#if defined __EMSCRIPTEN__

// Clarity's bridge to the kit. Every kit call runs on a thread of the engine's own, never the page's thread: the page's
// thread is the one that hands threads to the engine, so a call that waited there for the office's loop could wait for a
// thread nobody hands out. The kit's callbacks reach the page's thread as calls of Module.clarityCallback.
//
// A job is fourteen 32-bit words. The page writes [0] a function of the engine's table, [1] how many arguments (its low
// byte) and which of them are 64-bit integers (one bit each from bit 8: the word is zero-extended), [2..11] the arguments;
// the kit thread writes [12] the result and [13] 1 when the call threw.

#include <emscripten/emscripten.h>
#include <emscripten/proxying.h>
#include <emscripten/threading.h>

namespace
{
pthread_t g_aClarityKit;

EM_JS(void, clarity_call_js, (int* pJob), {
    var base = pJob >> 2;
    var count = HEAP32[base + 1] & 255;
    var wide = HEAP32[base + 1] >> 8;
    var args = [];
    for (var i = 0; i < count; i++)
        args.push(wide & (1 << i) ? BigInt(HEAP32[base + 2 + i] >>> 0) : HEAP32[base + 2 + i]);
    try {
        var r = wasmTable.get(HEAP32[base]).apply(null, args);
        HEAP32[base + 12] = typeof r === "number" ? r : 0;
        HEAP32[base + 13] = 0;
    } catch (e) {
        HEAP32[base + 12] = 0;
        HEAP32[base + 13] = 1;
    }
});

EM_JS(void, clarity_done_js, (int* pJob), {
    if (Module.clarityDone) Module.clarityDone(pJob);
});

EM_JS(void, clarity_ready_js, (), {
    if (Module.clarityKitReady) Module.clarityKitReady();
});

EM_JS(void, clarity_callback_js, (int nType, const char* pPayload, int nView), {
    if (Module.clarityCallback) Module.clarityCallback(nType, pPayload ? UTF8ToString(pPayload) : "", nView);
});

struct ClarityCallback
{
    int nType;
    char* pPayload;
    int nView;
};

void clarity_done(void* pJob) { clarity_done_js(static_cast<int*>(pJob)); }

void clarity_ready(void*) { clarity_ready_js(); }

void clarity_run(void* pJob)
{
    clarity_call_js(static_cast<int*>(pJob));
    emscripten_proxy_async(emscripten_proxy_get_system_queue(), emscripten_main_runtime_thread_id(),
                           clarity_done, pJob);
}

void clarity_deliver(void* p)
{
    ClarityCallback* pCallback = static_cast<ClarityCallback*>(p);
    clarity_callback_js(pCallback->nType, pCallback->pPayload, pCallback->nView);
    free(pCallback->pPayload);
    free(pCallback);
}

void clarity_callback(int nType, const char* pPayload, void* pData)
{
    ClarityCallback* p = static_cast<ClarityCallback*>(malloc(sizeof(ClarityCallback)));
    p->nType = nType;
    p->pPayload = pPayload ? strdup(pPayload) : nullptr;
    p->nView = static_cast<int>(reinterpret_cast<intptr_t>(pData));
    emscripten_proxy_async(emscripten_proxy_get_system_queue(), emscripten_main_runtime_thread_id(),
                           clarity_deliver, p);
}

void* clarity_kit_main(void*)
{
    emscripten_runtime_keepalive_push();
    emscripten_proxy_async(emscripten_proxy_get_system_queue(), emscripten_main_runtime_thread_id(),
                           clarity_ready, nullptr);
    return nullptr;
}
}

extern "C" EMSCRIPTEN_KEEPALIVE int clarity_kit_start()
{
    pthread_attr_t aAttr;
    pthread_attr_init(&aAttr);
    pthread_attr_setstacksize(&aAttr, 1024 * 1024);
    int nError = pthread_create(&g_aClarityKit, &aAttr, clarity_kit_main, nullptr);
    pthread_attr_destroy(&aAttr);
    return nError;
}

extern "C" EMSCRIPTEN_KEEPALIVE int clarity_kit_post(int* pJob)
{
    return emscripten_proxy_async(emscripten_proxy_get_system_queue(), g_aClarityKit, clarity_run, pJob) ? 0 : 1;
}

extern "C" EMSCRIPTEN_KEEPALIVE int clarity_callback_ptr()
{
    return static_cast<int>(reinterpret_cast<intptr_t>(&clarity_callback));
}

extern "C" EMSCRIPTEN_KEEPALIVE int clarity_hook_ptr()
{
    return static_cast<int>(reinterpret_cast<intptr_t>(&libreofficekit_hook_2));
}

#endif
