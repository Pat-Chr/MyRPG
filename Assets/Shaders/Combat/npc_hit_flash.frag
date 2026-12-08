uniform sampler2D texture;
uniform float flash;

void main()
{
	vec4 color = texture2D(texture, gl_TexCoord[0].xy) * gl_Color;
	gl_FragColor = vec4(mix(color.rgb, vec3(1.0), clamp(flash, 0.0, 1.0)), color.a);
}
