#pragma once

// Restrict the one-pixel stroke to the requested labels, including nested draws.
class ThinTextOutline
{
public:
	explicit ThinTextOutline(bool enabled) : previous(Active()) { Active() = enabled; }
	~ThinTextOutline() { Active() = previous; }
	ThinTextOutline(const ThinTextOutline&) = delete;
	ThinTextOutline& operator=(const ThinTextOutline&) = delete;

	static bool& Active()
	{
		static bool active = false;
		return active;
	}

	template<class Draw>
	static void DrawBorder(Draw draw)
	{
		glPushAttrib(GL_CURRENT_BIT);
		glColor4ub(8, 6, 4, 255);
		draw(-1, 0);
		draw(1, 0);
		draw(0, -1);
		draw(0, 1);
		glPopAttrib();
	}

private:
	bool previous;
};