/* Classic non-Carbon OSA. Resolve AppleScriptLib only for this request so
   disabling the AppleScript extension cannot stop Sprout launching.
   The Retro68 Multiverse headers provide CFM and Apple events, but not OSA.h. */
#include "bridge.h"
#include "kit.h"
#include <setjmp.h>

extern pascal ComponentInstance OpenDefaultComponent(OSType, OSType);
extern pascal int32_t CloseComponent(ComponentInstance);

typedef uint32_t ScriptID;
typedef struct {
    ConnectionID library;
    int32_t (*compile)(ComponentInstance, const AEDesc *, int32_t, ScriptID *);
    int32_t (*execute)(ComponentInstance, ScriptID, ScriptID, int32_t, ScriptID *);
    int32_t (*display)(ComponentInstance, ScriptID, DescType, int32_t, AEDesc *);
    int32_t (*error)(ComponentInstance, OSType, DescType, AEDesc *);
    int32_t (*dispose)(ComponentInstance, ScriptID);
    int32_t (*setActive)(ComponentInstance, UniversalProcPtr, int32_t);
    int32_t (*setSend)(ComponentInstance, UniversalProcPtr, int32_t);
    int32_t (*getSend)(ComponentInstance, UniversalProcPtr *, int32_t *);
    int32_t (*coerce)(ComponentInstance, ScriptID, DescType, int32_t, AEDesc *);
} OSA;

static bool load_osa(OSA *osa) {
    Str255 error, label;
    Ptr mainAddress, address;
    SymClass kind;
    if (GetSharedLibrary((const unsigned char *)"\016AppleScriptLib", kPowerPCArch, kReferenceCFrag,
                         &osa->library, &mainAddress, error))
        return false;
#define RESOLVE(member, name) do {                                                      \
        label[0] = sizeof(name) - 1;                                                    \
        memcpy(label + 1, name, label[0]);                                              \
        if (FindSymbol(osa->library, label, &address, &kind) || !address ||              \
            kind != kPEFTVectorSymbol)                                                  \
            return false;                                                               \
        osa->member = (__typeof__(osa->member))address;                                 \
    } while (0)
    RESOLVE(compile, "OSACompile");
    RESOLVE(execute, "OSAExecute");
    RESOLVE(display, "OSADisplay");
    RESOLVE(error, "OSAScriptError");
    RESOLVE(dispose, "OSADispose");
    RESOLVE(setActive, "OSASetActiveProc");
    RESOLVE(setSend, "OSASetSendProc");
    RESOLVE(getSend, "OSAGetSendProc");
    RESOLVE(coerce, "OSACoerceToDesc");
#undef RESOLVE
    return true;
}

/* Mixed Mode Pascal stack descriptors for OSErr(long) and OSASendProcPtr
   (4,4,4,2,4,4,4,4). Keep Apple's send/idle functions and shorten only waits. */
enum { ActiveInfo = 0xE0, SendInfo = 0x3FEFE0, NoUI = kAENeverInteract | 0x40,
       MaxDisplay = 8192, MaxNested = 4 };
typedef struct {
    OSA osa;
    UniversalProcPtr idle, hook;
    ComponentInstance nested[MaxNested];
    int depth;
    uint32_t start, budget, pumped;
    bool timedOut;
    UniversalProcPtr send;
    int32_t ref;
    /* A script can catch the stop error with try and carry on. After a short
       grace period, leave OSAExecute directly from its callback. */
    jmp_buf escape;
    uint32_t stopped;
    bool armed, stopping, sending;
} Run;

static OSErr stop_script(Run *run) {
    uint32_t now = TickCount();
    if (!run->stopping) {
        run->stopping = true;
        run->stopped = now;
    } else if (run->armed && !run->sending && now - run->stopped >= 30) {
        run->armed = false;
        longjmp(run->escape, 1);
    }
    return userCanceledErr;
}

static bool still_live(Run *run) {
    uint32_t now = TickCount();
    if (now != run->pumped) {
        run->pumped = now;
        pump(0);
    }
    return kit_live();
}

static pascal OSErr active(int32_t ref) {
    Run *run = (Run *)(intptr_t)ref;
    if (!still_live(run))
        return stop_script(run);
    if ((uint32_t)(TickCount() - run->start) >= run->budget) {
        run->timedOut = true;
        return stop_script(run);
    }
    return noErr;
}

static OSErr nested_error(OSA *osa, ComponentInstance component, int32_t code, AppleEvent *reply) {
    AEDesc number = {typeNull, NULL}, message = {typeNull, NULL};
    OSErr err;
    if (!osa->error(component, keyErrorNumber, typeSInt32, &number))
        err = AEPutParamDesc(reply, keyErrorNumber, &number);
    else
        err = AEPutParamPtr(reply, keyErrorNumber, typeSInt32, &code, sizeof code);
    if (!err && !osa->error(component, keyErrorString, typeChar, &message))
        err = AEPutParamDesc(reply, keyErrorString, &message);
    AEDisposeDesc(&message);
    AEDisposeDesc(&number);
    return err;
}

/* The "run script" addition opens a second component without our callbacks, so
   nothing could stop its script. Run plain text addressed to this app here
   instead, under the same deadline and Stop Server check. Leave files, compiled
   scripts, parameters, other languages and scripts for other apps alone. */
static bool run_nested(Run *run, AppleEvent *event, AppleEvent *reply, AESendMode mode,
                       OSErr *status) {
    OSType class = 0, id = 0, type = 0;
    Size size;
    ProcessSerialNumber target, psn = {0, kCurrentProcess};
    Boolean same = false;
    if (AEGetAttributePtr(event, keyEventClassAttr, typeType, &type, &class, sizeof class, &size) ||
        AEGetAttributePtr(event, keyEventIDAttr, typeType, &type, &id, sizeof id, &size) ||
        class != 'syso' || id != 'dsct' ||
        AESizeOfAttribute(event, keyAddressAttr, &type, &size) ||
        type != typeProcessSerialNumber || size != sizeof target ||
        AEGetAttributePtr(event, keyAddressAttr, typeProcessSerialNumber, &type, &target,
                          sizeof target, &size) ||
        SameProcess(&target, &psn, &same) || !same)
        return false;
    AEDesc source = {typeNull, NULL}, value = {typeNull, NULL}, self = {typeNull, NULL};
    if (!AESizeOfParam(event, 'plst', &type, &size) || !AESizeOfParam(event, 'scsy', &type, &size) ||
        AESizeOfParam(event, keyDirectObject, &type, &size) || (type != typeChar && type != 'STXT') ||
        AEGetParamDesc(event, keyDirectObject, typeChar, &source))
        return false;
    ComponentInstance component = NULL;
    ScriptID script = 0, result = 0;
    int32_t err;
    if (run->depth == MaxNested) {
        *status = -2706; /* AppleScript: stack overflow */
        goto done;
    }
    if (!(component = OpenDefaultComponent('osa ', 'ascr'))) {
        *status = memFullErr;
        goto done;
    }
    run->nested[run->depth++] = component;
    int32_t ref = (int32_t)(intptr_t)run;
    err = run->osa.setActive(component, run->idle, ref);
    if (!err)
        err = run->osa.setSend(component, run->hook, ref);
    if (!err)
        err = run->osa.compile(component, &source, NoUI, &script);
    AEDisposeDesc(&source);
    if (!err)
        err = active(ref);
    if (!err)
        err = run->osa.execute(component, script, 0, NoUI, &result);
    bool wantReply = reply && (mode & 0x3) != kAENoReply;
    if (!err && result && wantReply)
        err = run->osa.coerce(component, result, typeWildCard, 0, &value);
    if (err && run->stopping) {
        *status = userCanceledErr;
    } else if (!wantReply) {
        *status = noErr;
    } else if ((*status = AECreateDesc(typeProcessSerialNumber, &psn, sizeof psn, &self)) ||
               (*status = AECreateAppleEvent(kCoreEventClass, kAEAnswer, &self,
                                             kAutoGenerateReturnID, kAnyTransactionID, reply))) {
        AEDisposeDesc(reply);
    } else if (err) {
        *status = nested_error(&run->osa, component, err, reply);
        if (*status)
            AEDisposeDesc(reply);
    } else if (result) {
        *status = AEPutParamDesc(reply, keyDirectObject, &value);
        if (*status)
            AEDisposeDesc(reply);
    }
    if (result)
        run->osa.dispose(component, result);
    if (script)
        run->osa.dispose(component, script);
    CloseComponent(component);
    --run->depth;
done:
    AEDisposeDesc(&self);
    AEDisposeDesc(&value);
    AEDisposeDesc(&source);
    return true;
}

static pascal OSErr send_event(AppleEvent *event, AppleEvent *reply, AESendMode mode,
                               AESendPriority priority, int32_t timeout, IdleUPP idle,
                               EventFilterUPP filter, int32_t ref) {
    Run *run = (Run *)(intptr_t)ref;
    if (active(ref))
        return userCanceledErr;
    int32_t remaining = (int32_t)(run->budget - (uint32_t)(TickCount() - run->start));
    if (remaining <= 0) {
        run->timedOut = true;
        return userCanceledErr;
    }
    if (timeout < 0 || timeout > remaining)
        timeout = remaining;
    OSErr err;
    if (run_nested(run, event, reply, mode, &err))
        return err;
    run->sending = true;
    err = run->send ? (OSErr)CallUniversalProc(run->send, SendInfo, event, reply, mode, priority,
                                               timeout, idle, filter, run->ref)
                    : AESend(event, reply, mode, priority, timeout, idle, filter);
    run->sending = false;
    return err;
}

/* Its own function, so no local variable is live across setjmp. */
static __attribute__((noinline)) int32_t execute(OSA *osa, ComponentInstance component,
                                                 ScriptID script, Run *run, ScriptID *result) {
    if (setjmp(run->escape)) {
        while (run->depth)
            CloseComponent(run->nested[--run->depth]);
        *result = 0;
        return userCanceledErr;
    }
    run->armed = true;
    int32_t err = osa->execute(component, script, 0, NoUI, result);
    run->armed = false;
    return err;
}

/* A script can put arbitrary data in its error. Keep only the stage and
   number in the diagnostic journal. The client gets the actual OSA message. */
static void report(Output *out, const char *stage, int32_t number, const char *message,
                   size_t length, bool timeout) {
    char label[90];
    snprintf(label, sizeof label, "AppleScript %s (%ld)", stage, (long)number);
    activity_tool_error(label, strlen(label));
    print_json(out, "\"isError\":true,\"content\":[{\"type\":\"text\",\"text\":\"%s: ", label);
    escape_mac(out, message, length);
    print_json(out, "\"}],\"structuredContent\":{\"stage\":\"%s\",\"errorNumber\":%ld,"
               "\"timedOut\":%s,\"message\":", stage, (long)number, json_bool(timeout));
    quote_mac(out, message, length);
    puts_json(out, "}");
}

static void script_error(OSA *osa, ComponentInstance component, Output *out, const char *stage,
                         int32_t code) {
    AEDesc number = {typeNull, NULL}, message = {typeNull, NULL};
    if (!osa->error(component, keyErrorNumber, typeSInt32, &number) && number.dataHandle &&
        GetHandleSize(number.dataHandle) == sizeof(int32_t))
        memcpy(&code, *number.dataHandle, sizeof code);
    if (!osa->error(component, keyErrorString, typeChar, &message) && message.dataHandle &&
        GetHandleSize(message.dataHandle) > 0 && GetHandleSize(message.dataHandle) <= MaxDisplay) {
        HLock(message.dataHandle);
        report(out, stage, code, *message.dataHandle, GetHandleSize(message.dataHandle), false);
        HUnlock(message.dataHandle);
    } else {
        char text[100];
        snprintf(text, sizeof text, "AppleScript %s failed (%ld). No short message available.",
                 stage, (long)code);
        report(out, stage, code, text, strlen(text), false);
    }
    AEDisposeDesc(&message);
    AEDisposeDesc(&number);
}

void execute_applescript(Call *c, Output *out) {
    OSA osa = {0};
    ComponentInstance component = NULL;
    ScriptID script = 0, result = 0;
    AEDesc source = {typeNull, NULL}, display = {typeNull, NULL};
    UniversalProcPtr idle = NULL, send = NULL;
    Run run = {.start = TickCount(), .budget = (c->n[TimeoutMs] * 60 + 999) / 1000};
    int32_t ref = (int32_t)(intptr_t)&run;
    if (!load_osa(&osa) || !(component = OpenDefaultComponent('osa ', 'ascr'))) {
        error_result(out, "AppleScript is unavailable. Enable the AppleScript extension and restart.");
        goto done;
    }
    idle = NewRoutineDescriptor((ProcPtr)active, ActiveInfo, GetCurrentArchitecture());
    send = NewRoutineDescriptor((ProcPtr)send_event, SendInfo, GetCurrentArchitecture());
    if (!idle || !send || osa.setActive(component, idle, ref) ||
        osa.getSend(component, &run.send, &run.ref) || osa.setSend(component, send, ref)) {
        error_result(out, "Unable to install AppleScript timeout callbacks.");
        goto done;
    }
    if (AECreateDesc(typeChar, c->s[ScriptSource], strlen(c->s[ScriptSource]), &source)) {
        error_result(out, "Could not allocate the AppleScript source descriptor.");
        goto done;
    }
    run.osa = osa;
    run.idle = idle;
    run.hook = send;
    const char *stage = "compile";
    int32_t err = active(ref);
    if (!err)
        err = osa.compile(component, &source, NoUI, &script);
    if (!err && !active(ref)) {
        stage = "runtime";
        err = execute(&osa, component, script, &run, &result);
    }
    if (!err && !run.timedOut && result && still_live(&run)) {
        stage = "display";
        err = osa.display(component, result, typeChar, 0, &display);
    }
    if (!still_live(&run))
        out->failed = true;
    else if (run.timedOut) {
        const char text[] = "AppleScript timed out. Earlier actions may have completed.";
        report(out, "timeout", errAETimeout, text, sizeof text - 1, true);
    } else if (err)
        script_error(&osa, component, out, stage, err);
    else if (!result) {
        text_result(out, "No result", 9, false);
        puts_json(out, ",\"structuredContent\":{\"result\":null}");
    } else if (!display.dataHandle || GetHandleSize(display.dataHandle) > MaxDisplay)
        error_result(out, "AppleScript finished but its display result is unavailable or exceeds 8192 bytes.");
    else {
        Handle h = display.dataHandle;
        Size length = GetHandleSize(h);
        HLock(h);
        text_result(out, *h, length, false);
        puts_json(out, ",\"structuredContent\":{\"result\":");
        quote_mac(out, *h, length);
        puts_json(out, "}");
        HUnlock(h);
    }
done:
    AEDisposeDesc(&display);
    AEDisposeDesc(&source);
    if (result)
        osa.dispose(component, result);
    if (script)
        osa.dispose(component, script);
    if (component)
        CloseComponent(component);
    if (send)
        DisposeRoutineDescriptor(send);
    if (idle)
        DisposeRoutineDescriptor(idle);
    if (osa.library)
        CloseConnection(&osa.library);
}
