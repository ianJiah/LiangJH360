/* Scale2x / AdvMAME2x (EPX): Andrea Mazzoleni algorithm, single pass.       *
 * Zero-blur crisp pixel-art diagonal smoothing. 5 tex2D samples only.       *
 * s0 = game texture (POINT), c1 = textureDims.                              */
 float2 textureDims : register(c1);
 sampler2D detail : register(s0);
 struct PS_IN { float2 TexCoord : TEXCOORD0; };

 bool eq(float3 a, float3 b)
 {
     float3 d = abs(a - b);
     return (d.x + d.y + d.z) < 0.015;
 }

 float4 main(PS_IN In) : COLOR0
 {
     float2 ps = 1.0 / textureDims;
     float2 uv = In.TexCoord;
     float2 fp = frac(uv * textureDims);

     float3 B = tex2D(detail, uv + float2( 0.0,  -ps.y)).rgb;
     float3 D = tex2D(detail, uv + float2(-ps.x,  0.0 )).rgb;
     float3 E = tex2D(detail, uv).rgb;
     float3 F = tex2D(detail, uv + float2( ps.x,  0.0 )).rgb;
     float3 H = tex2D(detail, uv + float2( 0.0,   ps.y)).rgb;

     bool b_ne_h = !eq(B, H);
     bool d_ne_f = !eq(D, F);

     float3 E0 = (b_ne_h && d_ne_f && eq(D, B)) ? D : E;
     float3 E1 = (b_ne_h && d_ne_f && eq(B, F)) ? F : E;
     float3 E2 = (b_ne_h && d_ne_f && eq(D, H)) ? D : E;
     float3 E3 = (b_ne_h && d_ne_f && eq(H, F)) ? F : E;

     float3 top = (fp.x < 0.5) ? E0 : E1;
     float3 bot = (fp.x < 0.5) ? E2 : E3;
     float3 res = (fp.y < 0.5) ? top : bot;
     return float4(res, 1.0);
 }
