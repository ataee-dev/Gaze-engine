-- A soft fade and subtle breathing movement, evaluated in seconds.
function on_start()
    log("Director ready")
end

function on_event(tag, time)
    log(tag)
end

function on_frame(t, dt, duration)
    grade("fade", math.max(0, 1 - t / 0.55, 1 - (duration - t) / 0.8))
    grade("saturation", 1.04 + 0.025 * math.sin(t))
    offset_camera(0, 0.022 * math.sin(1.7 * t), 0)
end
