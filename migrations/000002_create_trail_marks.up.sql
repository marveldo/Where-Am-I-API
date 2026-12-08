-- The steps along a trail: turns (marked by hand or found automatically), landmarks, start and destination.
CREATE TABLE trail_marks (
    id         UUID             PRIMARY KEY DEFAULT gen_random_uuid(),
    trail_id   UUID             NOT NULL REFERENCES trails(id) ON DELETE CASCADE,
    seq        INTEGER          NOT NULL CHECK (seq >= 0),                 -- order the app sent them in
    lat        DOUBLE PRECISION NOT NULL CHECK (lat BETWEEN -90 AND 90),
    lng        DOUBLE PRECISION NOT NULL CHECK (lng BETWEEN -180 AND 180),
    marked_at  TIMESTAMPTZ,
    type       VARCHAR(10)      NOT NULL CHECK (type IN ('start', 'left', 'right', 'straight', 'landmark', 'dest')),
    label      VARCHAR(60),                                                -- e.g. "Sharp left"
    note       VARCHAR(400),                                               -- e.g. "Blue gate after the mosque"
    auto       BOOLEAN          NOT NULL DEFAULT FALSE,                    -- found by the app, not marked by hand
    photo_id   UUID,                                                       -- Cloudinary: trails/<trail_id>/<photo_id>
    UNIQUE (trail_id, seq)
);
