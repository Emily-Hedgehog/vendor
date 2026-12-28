#pragma once
#include<camera.h>
#include <glad/gl.h>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include<engine.h>


// An abstract camera class that processes input and calculates the corresponding Euler Angles, Vectors and Matrices for use in OpenGL
class playerCamera
{

public:
    // camera Attributes
    glm::vec3 Position;
    glm::vec3 Front;
    glm::vec3 Up;
    glm::vec3 Right;
    glm::vec3 WorldUp;
    // euler Angles
    float Yaw;
    float Pitch;
    // camera options
    float MovementSpeed;
    float MouseSensitivity;
    float Zoom;
    glm::vec3 movdir{0.0f};

    // constructor with vectors
    playerCamera(glm::vec3 position = glm::vec3(0.0f, 0.0f, 0.0f), glm::vec3 up = glm::vec3(0.0f, 1.0f, 0.0f), float yaw = YAW, float pitch = PITCH) : Front(glm::vec3(0.0f, 0.0f, -1.0f)), MovementSpeed(SPEED), MouseSensitivity(SENSITIVITY), Zoom(ZOOM)
    {
        Position = position;
        WorldUp = up;
        Yaw = yaw;
        Pitch = pitch;
        updateCameraVectors();
    }

    glm::vec3 getDir()
    {
        return movdir;
    }

    // constructor with scalar values
    playerCamera(float posX, float posY, float posZ, float upX, float upY, float upZ, float yaw, float pitch) : Front(glm::vec3(0.0f, 0.0f, -1.0f)), MovementSpeed(SPEED), MouseSensitivity(SENSITIVITY), Zoom(ZOOM)
    {
        Position = glm::vec3(posX, posY, posZ);
        WorldUp = glm::vec3(upX, upY, upZ);
        Yaw = yaw;
        Pitch = pitch;
        updateCameraVectors();
    }

    // returns the view matrix calculated using Euler Angles and the LookAt Matrix
    glm::mat4 GetViewMatrix()const
    {
        return glm::lookAt(Position, Position + Front, Up);
    }


    void ProcessKeyboard(Camera_Movement direction)
    {
        glm::vec3 movDir(0.0f);
        auto forward = glm::vec3(Front.x, 0.0f, Front.z);
        auto right = glm::vec3(this->Right);
        if (direction == FORWARD)
            movDir += forward;
        if (direction == BACKWARD)
            movDir -= forward;
        if (direction == LEFT)
            movDir -= right;
        if (direction == RIGHT)
            movDir += right;

        this->movdir = movDir;

    }

    // processes input received from a mouse input system. Expects the offset value in both the x and y direction.
    void ProcessMouseMovement(float xoffset, float yoffset, GLboolean constrainPitch = true)
    {
        xoffset *= MouseSensitivity;
        yoffset *= MouseSensitivity;

        Yaw   += xoffset;
        Pitch += yoffset;

        // make sure that when pitch is out of bounds, screen doesn't get flipped
        if (constrainPitch)
        {
            if (Pitch > 89.0f)
                Pitch = 89.0f;
            if (Pitch < -89.0f)
                Pitch = -89.0f;
        }

        // update Front, Right and Up Vectors using the updated Euler angles
        updateCameraVectors();
    }

    // processes input received from a mouse scroll-wheel event. Only requires input on the vertical wheel-axis
    void ProcessMouseScroll(float yoffset)
    {
        Zoom -= (float)yoffset;
        if (Zoom < 1.0f)
            Zoom = 1.0f;
        if (Zoom > 45.0f)
            Zoom = 45.0f;
    }

    void updateCameraPosition()
    {
        if (inCloseRange(Position.y, 3.7f, -1.0f))
        {
            if (inCloseRange(Position.x, 0.216f, 13.670f) && inCloseRange(Position.z, -7.670f, -6.330f))
            {
                room = ROOMTAG::CORRIDOR;
            }
            else if (inCloseRange(Position.z, -6.330f, -0.330f))
            {
                if (inCloseRange(Position.x, 0.216f, 8.674f))
                {
                    room = ROOMTAG::LIVINGROOM;
                }
                else if (inCloseRange(Position.x, 8.674f, 13.670f))
                {
                    room = ROOMTAG::KITCHEN;
                }
                else room = ROOMTAG::HALL;
            }
            else
            {
                if (inCloseRange(Position.x, 0.216f, 8.3301f))
                {
                    room = ROOMTAG::BEDROOM;
                }
                else if (inCloseRange(Position.x, 8.3301f, 11.671f))
                {
                    room = ROOMTAG::BATHROOM;
                }
                else if (inCloseRange(Position.x, 11.671f, 13.670f))
                {
                    room = ROOMTAG::UNILITYROOM;
                }
                else  room = ROOMTAG::HALL;
            }
        }
        else if (inCloseRange(Position.y, -3.0f, -1.0f))
        {
            if (inCloseRange(Position.z, -7.37f, -0.27f))
            {
                room = ROOMTAG::BSMT_MAINHALL;
            }
            else if (inCloseRange(Position.z, -8.5f, -7.37f))
            {
                room = ROOMTAG::BSMT_CORRIDOR;
            }
            else if (inCloseRange(Position.z, -8.5f, -13.73f))
            {
                if (inCloseRange(Position.x, 0.27f, 8.87f))
                {
                    room = ROOMTAG::BSMT_STORAGE;
                }
                else if (inCloseRange(Position.x, 8.87f, 14.37f))
                {
                    room = ROOMTAG::BSMT_WORKSHOP;
                }
                else room = ROOMTAG::BSMT_ELEC;
            }
            
        }
        else room = ROOMTAG::OUTOFMAP;
        
    }

    // calculates the front vector from the Camera's (updated) Euler Angles
    ROOMTAG room = ROOMTAG::OUTDOOR;
    
    private:
    void updateCameraVectors()
    {
        // calculate the new Front vector
        glm::vec3 front;
        front.x = cos(glm::radians(Yaw)) * cos(glm::radians(Pitch));
        front.y = sin(glm::radians(Pitch));
        front.z = sin(glm::radians(Yaw)) * cos(glm::radians(Pitch));
        Front = glm::normalize(front);
        // also re-calculate the Right and Up vector
        Right = glm::normalize(glm::cross(Front, WorldUp));  // normalize the vectors, because their length gets closer to 0 the more you look up or down which results in slower movement.
        Up    = glm::normalize(glm::cross(Right, Front));
    }


};

