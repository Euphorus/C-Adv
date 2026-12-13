#include "glad/glad.h"
#include "GLFW/glfw3.h"
#include <iostream>
#include <vector>
#include <random>
#include <chrono>
#include <map>
#include <string>


#define SCR_WIDTH 1208
#define SCR_HEIGHT 702

//Simple Vec2 data structures
struct Vec2
{
	float x, y;
	Vec2() : x(0.0f), y(0.0f) {}
	Vec2(float x, float y) : x(x), y(y) {}
};

//simple integer vector data structures
struct Vec2i
{
	int x, y;
	Vec2i() : x(0), y(0) {}
	Vec2i(int x, int y) : x(x), y(y) {}
	bool operator==(const Vec2i& other) const
	{
		return x == other.x && y == other.y;
	}
};

//simple vec3 data structure - rgb or xyz (for the future)
struct Vec3
{
	float r, g, b;
	Vec3() : r(0.0f), g(0.0f), b(0.0f) {}
	Vec3(float r, float g, float b) : r(r), g(g), b(b) {}
};

//Game constants
const int GRID_WIDTH = 20;
const int GRID_HEIGHT = 20;
const float UPDATE_INTERVAL = 0.15f; //seconds
const float CELL_WIDTH = 2.0f / GRID_WIDTH;
const float CELL_HEIGHT = 2.0f / GRID_HEIGHT;

//Game state
enum class Direction
{
	Up, 
	Down, 
	Left, 
	Right, 
	None
};
Direction snakeDir = Direction::None;
std::vector<Vec2i> snake = { Vec2i(5, 10), Vec2i(4, 10), Vec2i(3, 10) };
Vec2i fruit;
int score = 0;
bool gameOver = false;
bool gameStarted = false;
float timeSinceLastUpdate = 0.0f;
float snakeSpeed = UPDATE_INTERVAL;

const char* vertexShaderSource = R"(
	#version 330 core
	layout (location = 0) in vec2 aPos;
	uniform vec2 uOffset;
	uniform vec2 uScale;

	void main()
	{
		vec2 position = (aPos * uScale) * uOffset;
		gl_Position = vec4(position, 0.0, 1.0);
	}
)";

const char* fragmentShaderSource = R"(
	#version 330 core 
	out vec4 FragColor;
	uniform vec3 uColor;

	void main()
	{
		FragColor = vec4(uColor, 1.0);
	}
)";

//OpenGL objects
GLuint shaderProgram;
GLuint VAO, VBO;
GLuint uOffsetLoc, uScaleLoc, uColorLoc;

//Bitmap font - each character is 5x5 pixels
const int FONT_WIDTH = 5;
const int FONT_HEIGHT = 5;
const int FONT_SPACING = 1;


std::vector<float> vertices =
{
	 //position offset     //color offset
	 0.5f,  0.5f, 0.0f,    1.0f, 0.0f, 0.0f,
	-0.5f,  0.5f, 0.0f,    0.0f, 1.0f, 0.0f,
	-0.5f, -0.5f, 0.0f,    0.0f, 0.0f, 1.0f,
	 0.5f, -0.5f, 0.0f,    1.0f, 1.0f, 0.0f
};

std::vector<unsigned int> indices =
{
	0, 1, 2,
	0, 2, 3
};


int main()
{
	glfwInit();
	glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
	glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
	glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);

	GLFWwindow* window = glfwCreateWindow(SCR_WIDTH, SCR_HEIGHT, "Game Engine Creation", NULL, NULL);
	if (window == NULL)
	{
		std::cout << "Failed to create GLFW window" << std::endl;
		glfwTerminate();
		return -1;
	}
	glfwMakeContextCurrent(window);

	
	//glad: load all OpenGL functions pointers
	if (!gladLoadGLLoader((GLADloadproc)glfwGetProcAddress))
	{
		std::cout << "Failed to initialize GLAD" << std::endl;
		return -1;
	}

	//setting the vertex shader
	GLuint vertexShader = glCreateShader(GL_VERTEX_SHADER);
	glShaderSource(vertexShader, 1, &vertexShaderSource, nullptr);
	glCompileShader(vertexShader);

	//setting the fragment shader
	GLuint fragmentShader = glCreateShader(GL_FRAGMENT_SHADER);
	glShaderSource(fragmentShader, 1, &fragmentShaderSource, nullptr);
	glCompileShader(fragmentShader);

	GLint success;
	glGetShaderiv(vertexShader, GL_COMPILE_STATUS, &success);
	if (!success)
	{
		char infoLog[512];
		glGetShaderInfoLog(vertexShader, 512, nullptr, infoLog);
		std::cerr << "ERROR::VERTEX_SHADER::COMPILATION::FAILED" << infoLog << std::endl;
		//return -1;
	}

	glGetShaderiv(fragmentShader, GL_COMPILE_STATUS, &success);
	if (!success)
	{
		char infoLog[512];
		glGetShaderInfoLog(fragmentShader, 512, nullptr, infoLog);
		std::cerr << "ERROR::FRAGMENT_SHADER::COMPILATION::FAILED" << infoLog << std::endl;
		//return -1;
	}

	//time to bind the vertex and fragment shader together
	GLuint shaderProgram = glCreateProgram();
	glAttachShader(shaderProgram, vertexShader);
	glAttachShader(shaderProgram, fragmentShader);
	glLinkProgram(shaderProgram);

	glGetProgramiv(shaderProgram, GL_LINK_STATUS, &success);
	if (!success)
	{
		char infoLog[512];
		glGetProgramInfoLog(shaderProgram, 512, nullptr, infoLog);
		std::cerr << "ERROR::SHADER_PROGRAM::LINKING::FAILED" << infoLog << std::endl;

	}

	glDeleteShader(vertexShader);
	glDeleteShader(fragmentShader);
	//glDeleteProgram(shaderProgram);

	GLuint VBO, VAO, EBO;
	glGenBuffers(1, &VBO);
	glBindBuffer(GL_ARRAY_BUFFER, VBO);
	//sending the vertex data to GPU
	glBufferData(GL_ARRAY_BUFFER, vertices.size() * sizeof(float), vertices.data(), GL_STATIC_DRAW);
	glBindBuffer(GL_ARRAY_BUFFER, 0);

	glGenBuffers(1, &EBO);
	glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, EBO);
	glBufferData(GL_ELEMENT_ARRAY_BUFFER, indices.size() * sizeof(unsigned int), indices.data(), GL_STATIC_DRAW);
	glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0);

	//now we are going to create vertex array object 
	glGenVertexArrays(1, &VAO);
	glBindVertexArray(VAO);
	glBindBuffer(GL_ARRAY_BUFFER, VBO);
	glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, EBO);

	glVertexAttribPointer(0, 3, GL_FLOAT, false, 6 * sizeof(float), (void*)0);
	glEnableVertexAttribArray(0);

	glVertexAttribPointer(1, 3, GL_FLOAT, false, 6 * sizeof(float), (void*)(3 * sizeof(float)));
	glEnableVertexAttribArray(1);

	glBindBuffer(GL_ARRAY_BUFFER, 0);
	glBindVertexArray(0);

	GLint uColorLoc = glGetUniformLocation(shaderProgram, "uColor");
	GLint uOffsetLoc = glGetUniformLocation(shaderProgram, "uOffset");

	

	while (!glfwWindowShouldClose(window))
	{
		glClearColor(0.0f, 0.0f, 0.0f, 0.4f);
		glClear(GL_COLOR_BUFFER_BIT);

		//rendering 
		glUseProgram(shaderProgram);
		glUniform4f(uColorLoc, 1.0f, 1.0f, 1.0f, 1.0f);
		glBindVertexArray(VAO);
		glDrawElements(GL_TRIANGLES, 6, GL_UNSIGNED_INT, 0);

		glfwSwapBuffers(window);
		glfwPollEvents();
	}

	glfwTerminate();
	
	return 0;
}
