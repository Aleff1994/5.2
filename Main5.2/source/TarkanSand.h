#pragma once
#include "TarkanLavaMaterial.h"

namespace TarkanSand
{
    struct Material
    {
        GLuint id = 0;
        GLint texture = -1, coverage = -1, fog = -1;

        Material()
        {
            if (!GLEW_VERSION_2_0) return;
            const char* vertex = R"GLSL(#version 120
varying vec2 ground;
varying vec2 uv;
varying vec4 light;
varying float depth;
void main()
{
    gl_Position = ftransform();
    ground = gl_Vertex.xy;
    uv = gl_MultiTexCoord0.xy;
    light = gl_Color;
    depth = abs((gl_ModelViewMatrix * gl_Vertex).z);
}
)GLSL";
            const char* fragment = R"GLSL(#version 120
uniform sampler2D groundTile;
uniform float coverage;
uniform int fogEnabled;
varying vec2 ground;
varying vec2 uv;
varying vec4 light;
varying float depth;

// Wind-carved sand. All distances are in world units, independent of tile UVs.
float grainAt(vec2 cell)
{
    vec3 q = fract(vec3(cell.xyx) * vec3(.1031,.1030,.0973));
    q += dot(q,q.yzx+33.33);
    return fract((q.x+q.y)*q.z);
}
float bed(vec2 position)
{
    vec2 i=floor(position), t=fract(position);
    t=t*t*(3.0-2.0*t);
    return mix(mix(grainAt(i),grainAt(i+vec2(1.,0.)),t.x),
               mix(grainAt(i+vec2(0.,1.)),grainAt(i+vec2(1.)),t.x),t.y);
}
void main()
{
    vec4 base=texture2D(groundTile,uv);
    vec2 p=vec2(dot(ground,vec2(.88,.475)),dot(ground,vec2(-.475,.88)));
    float pixel=max(length(dFdx(ground)),length(dFdy(ground)));
    vec3 lum=vec3(.30,.59,.11);
    float raw=dot(base.rgb,lum);
    // Broad sand sheets and low banks. Light falls off more steeply on the lee side.
    float sweep=bed(p*vec2(.00113,.00083)+vec2(27.,7.));
    vec2 bankUV=p+vec2(137.*sweep,66.*sin(.005*p.x+sweep));
    float bank=bed(bankUV*vec2(.00235,.00124));
    float drift=bed(p*vec2(.0041,.0027)+vec2(9.,35.));
    float scour=bed(p*vec2(.009,.004)+bank*1.3);
    float crest=bank*.59+drift*.23+scour*.06+sweep*.12;
    vec2 dx=dFdx(ground), dy=dFdy(ground);
    vec2 gradient=vec2(dFdx(crest),dFdy(crest));
    float det=dx.x*dy.y-dx.y*dy.x;
    vec2 slope=(gradient.x*vec2(dy.y,-dy.x)+gradient.y*vec2(-dx.y,dx.x))
               /(abs(det)+.0001)*sign(det);
    vec3 normal=normalize(vec3(-slope*182.0,1.0));
    float sun=dot(normal,vec3(-.64,.38,.666));
    float shade=.33*(sun-.65)+.145*(crest-.48);
    // Fine saltation ridges break up before reaching the more compact sand.
    float pocket=smoothstep(.39,.74,scour*.53+drift*.47);
    float fine=1.0-smoothstep(2.4,6.0,pixel);
    float phase=p.x*.237+bank*14.0+scour*4.1+1.05*sin(.018*p.y+.008*p.x);
    float ripple=(sin(phase)+.23*sin(2.0*phase+.55))*.066*pocket*fine;
    float grain=dot(texture2D(groundTile,p*.0061).rgb-texture2D(groundTile,p*.0028).rgb,lum);
    float grit=grainAt(floor(ground*.53))-.5;
    float detail=clamp(raw-.49,-.18,.22)*.18+clamp(grain,-.2,.2)*.29;
    detail+=grit*.118*(1.-smoothstep(1.,3.6,pixel));
    vec3 sand=mix(vec3(.725,.454,.243),vec3(.978,.789,.53),.18+.51*drift+.31*sweep);
    sand+=vec3(1.,.91,.79)*(shade+ripple+detail);
    sand+=vec3(.006,.018,.055)*smoothstep(.0,.58,.58-sun);
    // Keep rock exposures dark, break up repeated dark spots on loose sand.
    float mask=coverage<.5 ? coverage*smoothstep(.24,.62,raw) : coverage;
    vec3 color=mix(base.rgb,clamp(sand,0.,1.),mask)*light.rgb;
    if(fogEnabled!=0)
        color=mix(gl_Fog.color.rgb,color,clamp((gl_Fog.end-depth)*gl_Fog.scale,0.,1.));
    gl_FragColor=vec4(color,base.a*light.a);
}
)GLSL";
            GLuint vs = TarkanLavaMaterial::Compile(GL_VERTEX_SHADER, vertex);
            GLuint fs = TarkanLavaMaterial::Compile(GL_FRAGMENT_SHADER, fragment);
            if (vs && fs) id = glCreateProgram();
            if (id)
            {
                glAttachShader(id, vs);
                glAttachShader(id, fs);
                glLinkProgram(id);
                GLint linked = 0;
                glGetProgramiv(id, GL_LINK_STATUS, &linked);
                if (!linked)
                {
                    char error[1024] = {};
                    glGetProgramInfoLog(id, sizeof(error), nullptr, error);
                    TarkanLavaMaterial::Log(error);
                    glDeleteProgram(id);
                    id = 0;
                }
            }
            if (vs) glDeleteShader(vs);
            if (fs) glDeleteShader(fs);
            if (!id) return;
            texture = glGetUniformLocation(id, "groundTile");
            coverage = glGetUniformLocation(id, "coverage");
            fog = glGetUniformLocation(id, "fogEnabled");
            TarkanLavaMaterial::Log("Tarkan V4 ready: desert sand, soft dune shading and wind-driven grains.");
        }
    };

    class Scope
    {
        bool active = false;
    public:
        Scope(bool tarkan, int tile)
        {
            if (!tarkan || tile < 0 || (tile > 4 && (tile < 7 || tile > 10))) return;
            static const bool enabled = GetPrivateProfileIntA("WorldVisual", "TarkanSand", 1, ".\\config.ini") != 0;
            if (!enabled) return;
            static Material material;
            if (!material.id) return;
            GLint previous = 0;
            glGetIntegerv(GL_CURRENT_PROGRAM, &previous);
            if (previous) return;
            GLint unit = GL_TEXTURE0;
            glGetIntegerv(GL_ACTIVE_TEXTURE, &unit);
            glUseProgram(material.id);
            glUniform1i(material.texture, unit - GL_TEXTURE0);
            glUniform1i(material.fog, glIsEnabled(GL_FOG) ? 1 : 0);
            glUniform1f(material.coverage, tile >= 7 ? .36f : tile == 1 ? .92f : .98f);
            active = true;
        }
        ~Scope() { if (active) glUseProgram(0); }
        Scope(const Scope&) = delete;
        Scope& operator=(const Scope&) = delete;
    };
}
