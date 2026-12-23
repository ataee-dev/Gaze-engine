-- Place a single rock or tree in the editor and replace 17 with its ID.
function on_frame(t, dt, duration)
    local x,y,z = position(17)
    if x then
        move(17, x, y + 0.3 * math.sin(t * 2.0), z)
        rotate(17, 0, t * 24, 0)
    end
end
