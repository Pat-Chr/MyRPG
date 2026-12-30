uniform float progress;

void main()
{
	vec2 p = gl_TexCoord[0].xy;
	float front = step(0.13, p.x) * step(p.x, 0.78) * step(0.25, p.y) * step(p.y, 0.88);
	float top = step(0.13, p.x) * step(p.x, 0.78) * step(0.10, p.y) * step(p.y, 0.25);
	float side = step(0.78, p.x) * step(p.x, 0.91) * step(0.25, p.y) * step(p.y, 0.88);
	float mask = max(front, max(top, side));
	float edge = max(1.0 - smoothstep(0.0, 0.018, abs(p.x - 0.13)),
		max(1.0 - smoothstep(0.0, 0.018, abs(p.x - 0.78)),
		max(1.0 - smoothstep(0.0, 0.018, abs(p.y - 0.25)),
			1.0 - smoothstep(0.0, 0.018, abs(p.y - 0.88)))));
	float glint = pow(max(0.0, sin(p.x * 17.0 + p.y * 11.0 - progress * 18.0)), 18.0);
	vec3 color = mix(vec3(0.30, 0.70, 0.92), vec3(0.80, 0.97, 1.0), clamp(edge + glint * 0.6 + top * 0.3, 0.0, 1.0));
	float fade = smoothstep(0.0, 0.04, progress) * (1.0 - smoothstep(0.91, 1.0, progress));
	gl_FragColor = vec4(color, mask * fade * (0.32 + edge * 0.38 + glint * 0.18));
}
