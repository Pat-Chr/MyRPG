uniform sampler2D texture;
uniform float time;
uniform float flash;
uniform int spriteMode;

void main()
{
	float pulse = 0.75 + 0.25 * sin(time * 4.0);
	if (spriteMode == 1)
	{
		vec4 color = texture2D(texture, gl_TexCoord[0].xy) * gl_Color;
		vec3 blue = mix(color.rgb, vec3(0.20, 0.55, 1.0), 0.30 * pulse);
		gl_FragColor = vec4(mix(blue, vec3(1.0), clamp(flash, 0.0, 1.0)), color.a);
	}
	else
	{
		vec2 p = (gl_TexCoord[0].xy - vec2(0.5)) * vec2(1.0, 1.1);
		float glow = (1.0 - smoothstep(0.10, 0.50, length(p))) * 0.45 * pulse;
		gl_FragColor = vec4(0.10, 0.45, 1.0, glow);
	}
}
