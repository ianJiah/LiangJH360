/* 2xSaI: Derek Liauw Kie Fa (Kreed) classic 2xSaI upscaler, single pass.    *
 * Adapted to Salvia/LiangJH360 D3D9 ps_3_0 pipeline (Win32 & Xbox 360).     *
 * s0 = game texture (POINT), c1 = textureDims.                              */
 float2 textureDims : register(c1);
 sampler2D detail : register(s0);
 struct PS_IN { float2 TexCoord : TEXCOORD0; };

 bool eq(float3 a, float3 b)
 {
     float3 d = abs(a - b);
     return (d.x + d.y + d.z) < 0.015;
 }

 float getResult(float3 A, float3 B, float3 C, float3 D)
 {
     float x = (eq(A, C) ? 1.0 : 0.0) + (eq(A, D) ? 1.0 : 0.0);
     float y = ((!eq(A, C) && eq(B, C)) ? 1.0 : 0.0) + ((!eq(A, D) && eq(B, D)) ? 1.0 : 0.0);
     float r = 0.0;
     if (x <= 1.0) r += 1.0;
     if (y <= 1.0) r -= 1.0;
     return r;
 }

 float4 main(PS_IN In) : COLOR0
 {
     float2 ps = 1.0 / textureDims;
     float dx = ps.x;
     float dy = ps.y;
     float2 uv = In.TexCoord;
     float2 fp = frac(uv * textureDims);

     float3 B0 = tex2D(detail, uv + float2(-dx,      -dy)).rgb;
     float3 B1 = tex2D(detail, uv + float2( 0.0,     -dy)).rgb;
     float3 B2 = tex2D(detail, uv + float2( dx,      -dy)).rgb;
     float3 B3 = tex2D(detail, uv + float2( 2.0*dx,  -dy)).rgb;

     float3 c4 = tex2D(detail, uv + float2(-dx,      0.0)).rgb;
     float3 c5 = tex2D(detail, uv).rgb;
     float3 c6 = tex2D(detail, uv + float2( dx,      0.0)).rgb;
     float3 S2 = tex2D(detail, uv + float2( 2.0*dx,  0.0)).rgb;

     float3 c1 = tex2D(detail, uv + float2(-dx,       dy)).rgb;
     float3 c2 = tex2D(detail, uv + float2( 0.0,      dy)).rgb;
     float3 c3 = tex2D(detail, uv + float2( dx,       dy)).rgb;
     float3 S1 = tex2D(detail, uv + float2( 2.0*dx,   dy)).rgb;

     float3 A0 = tex2D(detail, uv + float2(-dx,     2.0*dy)).rgb;
     float3 A1 = tex2D(detail, uv + float2( 0.0,    2.0*dy)).rgb;
     float3 A2 = tex2D(detail, uv + float2( dx,     2.0*dy)).rgb;

     float3 product0 = c5;
     float3 product1, product2, product3;

     bool eq26 = eq(c2, c6);
     bool eq53 = eq(c5, c3);

     if (eq53 && !eq26)
     {
         if ((eq(c5, B1) && eq(c6, S1)) || (eq(c5, c2) && eq(c5, B2) && !eq(B1, c6) && eq(c6, B3)))
             product1 = c5;
         else
             product1 = 0.5 * (c5 + c6);

         if ((eq(c5, c4) && eq(c2, A2)) || (eq(c5, c6) && eq(c5, c1) && !eq(c4, c2) && eq(c2, A0)))
             product2 = c5;
         else
             product2 = 0.5 * (c5 + c2);

         product3 = c5;
     }
     else if (eq26 && !eq53)
     {
         if ((eq(c6, B2) && eq(c5, c1)) || (eq(c6, c3) && eq(c6, B1) && !eq(c5, B2) && eq(c5, B0)))
             product1 = c6;
         else
             product1 = 0.5 * (c5 + c6);

         if ((eq(c2, c1) && eq(c5, B2)) || (eq(c2, c3) && eq(c2, c4) && !eq(c5, c1) && eq(c5, B0)))
             product2 = c2;
         else
             product2 = 0.5 * (c5 + c2);

         product3 = c6;
     }
     else if (eq53 && eq26)
     {
         if (eq(c5, c6))
         {
             product1 = c5;
             product2 = c5;
             product3 = c5;
         }
         else
         {
             product1 = 0.5 * (c5 + c6);
             product2 = 0.5 * (c5 + c2);
             float r = 0.0;
             r += getResult(c6, c5, c1, A1);
             r += getResult(c6, c5, c4, B1);
             r += getResult(c6, c5, A2, S1);
             r += getResult(c6, c5, B2, S2);
             if (r > 0.0)
                 product3 = c6;
             else if (r < 0.0)
                 product3 = c5;
             else
                 product3 = 0.25 * (c5 + c6 + c2 + c3);
         }
     }
     else
     {
         product3 = 0.25 * (c5 + c6 + c2 + c3);

         if (eq(c5, c2) && eq(c5, B2) && !eq(B1, c6) && eq(c6, B3))
             product1 = c5;
         else if (eq(c6, c3) && eq(c6, B1) && !eq(c5, B2) && eq(c5, B0))
             product1 = c6;
         else
             product1 = 0.5 * (c5 + c6);

         if (eq(c5, c6) && eq(c5, c1) && !eq(c4, c2) && eq(c2, A0))
             product2 = c5;
         else if (eq(c2, c3) && eq(c2, c4) && !eq(c5, c1) && eq(c5, B0))
             product2 = c2;
         else
             product2 = 0.5 * (c5 + c2);
     }

     float3 top = (fp.x < 0.5) ? product0 : product1;
     float3 bot = (fp.x < 0.5) ? product2 : product3;
     float3 res = (fp.y < 0.5) ? top : bot;
     return float4(res, 1.0);
 }
