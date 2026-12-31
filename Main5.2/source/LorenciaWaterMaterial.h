#pragma once

// Compatibility-profile water material. Uses existing terrain geometry/batches.
// Environment reflection is an analytic sky, NOT a mirrored scene capture.
namespace LorenciaWaterMaterial
{
    struct ShoreProfile { bool enabled=false,bed=false,fadeBankEdge=false,shoreExtension=false;GLuint mask=0,bank=0;float scaleU=.0025f,scaleV=.0025f; };
    inline ShoreProfile& Shore(){static ShoreProfile s;return s;}
    struct Program
    {
        GLuint id;
        GLint time, eye, sun, sky, detail, texture, fog, contacts, contactCount, shoreEnabled, shoreMask, bankTexture, bankScale, bedEnabled, opacity;
        bool attempted;
        Program() : id(0), attempted(false) {}
    };

    inline void Log(const char* stage, const char* message)
    {
        FILE* file = fopen("WaterMaterial.log", "a");
        if (!file) return;
        fprintf(file, "%s: %s\n", stage, message);
        fclose(file);
    }

    inline GLuint Compile(GLenum type, const char* source)
    {
        GLuint shader = glCreateShader(type);
        if (!shader) return 0;
        glShaderSource(shader, 1, &source, NULL);
        glCompileShader(shader);
        GLint ok = GL_FALSE;
        glGetShaderiv(shader, GL_COMPILE_STATUS, &ok);
        if (ok) return shader;
        char message[2048] = {};
        glGetShaderInfoLog(shader, sizeof(message), NULL, message);
        Log("compile failed; legacy water retained", message);
        glDeleteShader(shader);
        return 0;
    }

    inline Program& GetProgram()
    {
        static Program p;
        if (p.attempted) return p;
        p.attempted = true;
        if (!GLEW_VERSION_2_0)
        {
            Log("unavailable", "OpenGL 2.0 required; legacy water retained");
            return p;
        }
        const char* vertex = R"GLSL(#version 120
uniform float seconds;
uniform vec4 contactRipples[8];
uniform int contactCount;
varying vec3 worldPosition;
varying vec2 waterUV;
varying vec4 tint;
varying float fogDistance;
void main() {
    vec4 surface=gl_Vertex;
    float a=dot(surface.xy,vec2(.012,.007))+seconds*.85;
    float b=dot(surface.xy,vec2(-.019,.023))-seconds*1.15;
    surface.z+=2.4*sin(a)+1.8*sin(b);
    for(int r=0;r<8;++r){
        if(r>=contactCount)break;
        float distance=length(surface.xy-contactRipples[r].xy);
        float age=contactRipples[r].z;
        float ring=distance-age*72.0;
        float envelope=max(0.0,1.0-abs(ring)/24.0)*max(0.0,1.0-age/1.8);
        surface.z+=sin(ring*.18)*envelope*contactRipples[r].w*9.0;
    }
    worldPosition = surface.xyz;
    waterUV = gl_MultiTexCoord0.xy;
    tint = gl_Color;
    fogDistance = abs((gl_ModelViewMatrix * surface).z);
    gl_Position = gl_ModelViewProjectionMatrix * surface;
}
)GLSL";
        const char* fragment = R"GLSL(#version 120
uniform sampler2D waterTexture;
uniform sampler2D shoreMask, bankTexture;
uniform int shoreEnabled;
uniform int bedEnabled;
uniform float waterOpacity;
uniform vec2 bankScale;
uniform float seconds;
uniform vec4 contactRipples[8];
uniform int contactCount;
uniform vec3 eyePosition;
uniform vec3 sunDirection;
uniform vec3 skyColor;
uniform float detailLevel;
uniform int fogEnabled;
varying vec3 worldPosition;
varying vec2 waterUV;
varying vec4 tint;
varying float fogDistance;
void main() {
    vec2 p = worldPosition.xy;
    // Analytic slopes of crossing wave trains, continuous across tile edges.
    float a = dot(p, vec2(0.012, 0.007)) + seconds * 0.85;
    float b = dot(p, vec2(-0.019, 0.023)) - seconds * 1.15;
    vec2 slope = vec2(0.11, 0.06417) * cos(a)
               + vec2(-0.057, 0.069) * cos(b);
    if (detailLevel > 0.5) {
        float c = dot(p, vec2(0.057, 0.043)) + seconds * 2.15;
        float d = dot(p, vec2(-0.083, 0.067)) - seconds * 2.7;
        float footprint = max(length(dFdx(p)), length(dFdy(p)));
        float fineFade = 1.0 - smoothstep(5.0, 18.0, footprint);
        slope += (vec2(0.0342, 0.0258) * cos(c)
                + vec2(-0.018, 0.0145) * cos(d)) * fineFade;
    }
    for(int r=0;r<8;++r){
        if(r>=contactCount)break;
        vec2 delta=p-contactRipples[r].xy;float distance=length(delta);
        float age=contactRipples[r].z;float ring=distance-age*72.0;
        float envelope=max(0.0,1.0-abs(ring)/24.0)*max(0.0,1.0-age/1.8);
        slope+=delta/max(distance,.01)*cos(ring*.18)*envelope*contactRipples[r].w;
    }
    vec3 n = normalize(vec3(-slope, 1.0));
    vec3 view = normalize(eyePosition - worldPosition + vec3(0.0, 0.0, 0.001));
    vec3 reflected = reflect(-view, n);
    float facing = clamp(dot(n, view), 0.0, 1.0);
    float fresnel = 0.02 + 0.98 * pow(1.0 - facing, 5.0);
    vec3 horizon = skyColor * 0.85 + vec3(0.10, 0.12, 0.13);
    vec3 sky = mix(horizon, skyColor, clamp(reflected.z, 0.0, 1.0));
    vec3 sun = normalize(sunDirection + vec3(0.0, 0.0, 0.001));
    // Filter the highlight footprint to limit sparkling at distant pixels.
    float sunDot = max(dot(reflected, sun), 0.0);
    float exponent = mix(140.0, 48.0, clamp(fwidth(sunDot) * 160.0, 0.0, 1.0));
    float highlight = pow(sunDot, exponent) * (exponent / 140.0);
    vec4 original = texture2D(waterTexture, waterUV + slope * 0.025);
    // Analytic surface tone; the old photograph RGB does not shape the material.
    float surfaceDetail=.38+.16*sin(a*.43+b*.67+seconds*.18)+.10*length(slope);
    vec3 body = mix(vec3(0.045, 0.17, 0.19), vec3(0.095, 0.32, 0.34), surfaceDetail);
    float light = clamp(dot(tint.rgb, vec3(0.299, 0.587, 0.114)), 0.55, 1.35);
    vec3 color = mix(body * light * 1.10, sky, fresnel);
    // Moving crests remain subtle away from the sun reflection.
    float crest=pow(.5+.5*sin(a),8.0)*(.45+.55*(.5+.5*sin(b)));
    color+=vec3(.018,.032,.034)*crest;
    color += vec3(1.0, 0.86, 0.62) * highlight * clamp(sun.z * 3.0, 0.0, 1.0);

    vec3 openWaterColor = color;
    float opticalAlpha=waterOpacity;
    if(shoreEnabled!=0){
        vec2 maskUV = p / 25600.0;
        // The mask texel is centered on the geometric tile; no half-tile shift.
        float coverage = texture2D(shoreMask, maskUV).r;
        float wet=smoothstep(.35,.80,coverage);
        opticalAlpha=mix(1.0,waterOpacity,wet);
        vec3 bank=texture2D(bankTexture,p*bankScale).rgb*tint.rgb;
        color=mix(bank,color,wet);
        float foam=exp(-pow((coverage-.77)*18.0,2.0))*.055;
        color+=vec3(.55,.67,.58)*foam;
        if (shoreEnabled == 2)
            opticalAlpha = waterOpacity * smoothstep(0.30, 0.85, coverage);
        else if (shoreEnabled == 3)
        {
            color = openWaterColor;
            opticalAlpha = waterOpacity * smoothstep(0.08, 0.64, coverage);
        }
    }
    if (fogEnabled != 0) {
        float fogFactor;
        if (gl_Fog.scale > 0.0)
            fogFactor = clamp((gl_Fog.end - fogDistance) * gl_Fog.scale, 0.0, 1.0);
        else fogFactor = 1.0;
        color = mix(gl_Fog.color.rgb, color, fogFactor);
    }
    gl_FragColor = vec4(color, original.a * tint.a * opticalAlpha);
}
)GLSL";
        GLuint vs = Compile(GL_VERTEX_SHADER, vertex);
        GLuint fs = Compile(GL_FRAGMENT_SHADER, fragment);
        if (!vs || !fs)
        {
            if (vs) glDeleteShader(vs);
            if (fs) glDeleteShader(fs);
            return p;
        }
        p.id = glCreateProgram();
        if (p.id)
        {
            glAttachShader(p.id, vs);
            glAttachShader(p.id, fs);
            glLinkProgram(p.id);
            GLint ok = GL_FALSE;
            glGetProgramiv(p.id, GL_LINK_STATUS, &ok);
            if (!ok)
            {
                char message[2048] = {};
                glGetProgramInfoLog(p.id, sizeof(message), NULL, message);
                Log("link failed; legacy water retained", message);
                glDeleteProgram(p.id);
                p.id = 0;
            }
        }
        glDeleteShader(vs);
        glDeleteShader(fs);
        if (!p.id) return p;
        p.contacts=glGetUniformLocation(p.id,"contactRipples[0]");
        p.contactCount=glGetUniformLocation(p.id,"contactCount");
        p.time = glGetUniformLocation(p.id, "seconds");
        p.eye = glGetUniformLocation(p.id, "eyePosition");
        p.sun = glGetUniformLocation(p.id, "sunDirection");
        p.sky = glGetUniformLocation(p.id, "skyColor");
        p.detail = glGetUniformLocation(p.id, "detailLevel");
        p.texture = glGetUniformLocation(p.id, "waterTexture");
        p.fog = glGetUniformLocation(p.id, "fogEnabled");
        p.shoreEnabled=glGetUniformLocation(p.id,"shoreEnabled");p.shoreMask=glGetUniformLocation(p.id,"shoreMask");p.bankTexture=glGetUniformLocation(p.id,"bankTexture");p.bankScale=glGetUniformLocation(p.id,"bankScale");p.bedEnabled=glGetUniformLocation(p.id,"bedEnabled");p.opacity=glGetUniformLocation(p.id,"waterOpacity");
        Log("ready", "Lorencia per-pixel water; analytic sky reflection; no scene reflection");
        return p;
    }

    class Scope
    {
        GLint previous;
        bool active;
        GLboolean wasBlend=GL_FALSE,wasDepth=GL_TRUE;GLint blendSrc=GL_ONE,blendDst=GL_ZERO;
        bool shoreBound=false;GLint oldMask=0,oldBank=0,oldUnit=GL_TEXTURE0;
    public:
        Scope(bool enabled, float seconds, const float* eye, const float* sun,
              const float* sky, float fps) : previous(0), active(false)
        {
            if (!enabled) return;
            Program& p = GetProgram();
            if (!p.id) return;
            glGetIntegerv(GL_CURRENT_PROGRAM, &previous);
            // Do not replace another material owned by an active renderer.
            if (previous != 0) return;
            GLint unit = GL_TEXTURE0;
            glGetIntegerv(GL_ACTIVE_TEXTURE, &unit);
            glUseProgram(p.id);
            float contacts[8][4];int count=WaterWorld::ShaderRipples(contacts);
            glUniform1i(p.contactCount,count);
            if(count)glUniform4fv(p.contacts,count,&contacts[0][0]);
            glUniform1f(p.time, seconds);
            glUniform3fv(p.eye, 1, eye);
            glUniform3fv(p.sun, 1, sun);
            glUniform3fv(p.sky, 1, sky);
            glUniform1f(p.detail, fps <= 0.f || fps >= 58.f ? 1.f : 0.f);
            glUniform1i(p.texture, unit - GL_TEXTURE0);
            glUniform1i(p.fog, glIsEnabled(GL_FOG) ? 1 : 0);
            const auto& shore=Shore();
            const bool useShore=shore.enabled&&shore.mask&&shore.bank&&unit==GL_TEXTURE0;
            glUniform1i(p.shoreEnabled,useShore ? (shore.shoreExtension ? 3 : (shore.fadeBankEdge ? 2 : 1)) : 0);glUniform1i(p.bedEnabled,shore.bed?1:0);
            if(useShore){
                oldUnit=unit;glActiveTexture(GL_TEXTURE1);glGetIntegerv(GL_TEXTURE_BINDING_2D,&oldMask);glBindTexture(GL_TEXTURE_2D,shore.mask);
                glActiveTexture(GL_TEXTURE2);glGetIntegerv(GL_TEXTURE_BINDING_2D,&oldBank);glBindTexture(GL_TEXTURE_2D,shore.bank);
                glUniform2f(p.bankScale,shore.scaleU,shore.scaleV);glUniform1i(p.shoreMask,1);glUniform1i(p.bankTexture,2);glActiveTexture(unit);shoreBound=true;
            }
            static DWORD opacityTick=0;static float opacity=.40f;DWORD opacityNow=GetTickCount();
            if(!opacityTick||opacityNow-opacityTick>=1000){opacityTick=opacityNow;int value=GetPrivateProfileIntA("WaterVisual","SurfaceOpacity",40,".\\config.ini");value=value<15?15:value>80?80:value;opacity=value*.01f;}
            glUniform1f(p.opacity,opacity);wasBlend=glIsEnabled(GL_BLEND);glGetBooleanv(GL_DEPTH_WRITEMASK,&wasDepth);glGetIntegerv(GL_BLEND_SRC,&blendSrc);glGetIntegerv(GL_BLEND_DST,&blendDst);
            glEnable(GL_BLEND);glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);glDepthMask(GL_FALSE);
            active = true;
        }
        ~Scope() { if(shoreBound){glActiveTexture(GL_TEXTURE1);glBindTexture(GL_TEXTURE_2D,oldMask);glActiveTexture(GL_TEXTURE2);glBindTexture(GL_TEXTURE_2D,oldBank);glActiveTexture(oldUnit);}if (active) {glBlendFunc(blendSrc,blendDst);if(!wasBlend)glDisable(GL_BLEND);glDepthMask(wasDepth);glUseProgram(previous);} }
    private:
        Scope(const Scope&);
        Scope& operator=(const Scope&);
    };
}
