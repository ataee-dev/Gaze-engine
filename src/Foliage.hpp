#pragma once
#include <cmath>
#include <stdexcept>
namespace gaze {
// Y-up, rooted at the object's origin. Give all parts of one plant the
// same height and bend, so a shared point follows the same wind trajectory.
struct Foliage {
    float height=0; // object units, zero for rigid surfaces
    float bend=0;   // maximum tip excursion / height at wind strength 1
    void validate() const {
        if(!(height>=0 && std::isfinite(height) && bend>=0 && bend<=.15f &&
             (height>0 || bend==0)))throw std::invalid_argument("Invalid vegetation dimensions");
    }
    float padding() const {return 2.f*height*bend;}
};
}
